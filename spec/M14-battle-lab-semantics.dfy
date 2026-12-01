module M14BattleLab {
  // The UI, parser, catalog and combat engine are explicit adapter boundaries.
  datatype Expr = Atom(signal: int, ge: bool, value: int) | All(left: Expr, right: Expr) | Any(left: Expr, right: Expr) | Not(child: Expr)
  datatype Observation = Observation(round: int, ships: int, shields: int, enemyRange: int, reach: int, elapsed: int)
  datatype Rule = Rule(state: string, guard: Expr, tactic: int, primary: int, fallback: int, next: string)
  datatype Runtime = Runtime(state: string, entered: int)

  function Nodes(e: Expr): nat {
    match e
    case Atom(_,_,_) => 1
    case All(a,b) => 1+Nodes(a)+Nodes(b)
    case Any(a,b) => 1+Nodes(a)+Nodes(b)
    case Not(a) => 1+Nodes(a)
  }
  function Depth(e: Expr): nat {
    match e
    case Atom(_,_,_) => 1
    case All(a,b) => 1+(if Depth(a)>Depth(b) then Depth(a) else Depth(b))
    case Any(a,b) => 1+(if Depth(a)>Depth(b) then Depth(a) else Depth(b))
    case Not(a) => 1+Depth(a)
  }
  predicate ValidExpr(e: Expr) {
    Nodes(e)<=64 && Depth(e)<=8 &&
    match e
    case Atom(s,g,v) => 0<=s<8 && (if s==0 then !g && v==0 else
      (if s==1 then 1<=v<=16 else if s==6 then 0<=v<=1 else if s==4 || s==5 || s==7 then 0<=v<=15 else 0<=v<=100))
    case All(a,b) => ValidExpr(a) && ValidExpr(b)
    case Any(a,b) => ValidExpr(a) && ValidExpr(b)
    case Not(a) => ValidExpr(a)
  }
  function Signal(s: int,o: Observation): int {
    if s==1 then o.round else if s==2 then o.ships else if s==3 then o.shields
    else if s==4 then o.enemyRange else if s==5 then o.reach
    else if s==6 then (if o.enemyRange>=0 && o.reach>0 && o.enemyRange<=o.reach then 1 else 0)
    else o.elapsed
  }
  function Eval(e: Expr,o: Observation): bool {
    match e
    case Atom(s,g,v) => if s==0 then true else if s==4 && o.enemyRange<0 then false else
      if g then Signal(s,o)>=v else Signal(s,o)<=v
    case All(a,b) => Eval(a,o) && Eval(b,o)
    case Any(a,b) => Eval(a,o) || Eval(b,o)
    case Not(a) => !Eval(a,o)
  }
  function Match(r: Rule,o: Observation,state: string): bool {
    (r.state=="" || r.state==state) && Eval(r.guard,o)
  }
  function First(rules: seq<Rule>,o: Observation,state: string): int
    ensures -1<=First(rules,o,state)<|rules|
    ensures First(rules,o,state)>=0 ==> Match(rules[First(rules,o,state)],o,state)
    ensures forall j :: 0<=j<|rules| && (First(rules,o,state)==-1 || j<First(rules,o,state)) ==> !Match(rules[j],o,state)
  {
    if |rules|==0 then -1 else if Match(rules[0],o,state) then 0 else
    var tail := First(rules[1..],o,state); if tail<0 then -1 else tail+1
  }
  function Elapsed(round: int,entered: int): int {
    if round-entered<0 then 0 else if round-entered>15 then 15 else round-entered
  }
  function Init(states: seq<string>): Runtime { Runtime(if |states|==0 then "" else states[0],1) }
  function Transition(r: Runtime,rule: Rule,round: int): Runtime {
    if rule.next=="" then r else Runtime(rule.next,round)
  }
  function EffectiveTactic(retreating: bool,requested: int): int { if retreating then 0 else requested }
  predicate ValidRule(r: Rule,states: seq<string>) {
    ValidExpr(r.guard) && 0<=r.tactic<=5 && 0<=r.primary<=7 && 0<=r.fallback<=7 &&
    (r.state=="" || r.state in states) && (r.next=="" || r.next in states)
  }
  predicate Unconditional(r: Rule) { r.guard.Atom? && r.guard.signal==0 }
  predicate ValidProgram(states: seq<string>,rules: seq<Rule>,bytes: nat) {
    |states|<=16 && |rules|<=32 && bytes<=8192 &&
    (forall i :: 0<=i<|states| ==> 1<=|states[i]|<=24) &&
    (forall i,j :: 0<=i<j<|states| ==> states[i]!=states[j]) &&
    (forall r :: r in rules ==> ValidRule(r,states)) &&
    (forall i,j :: 0<=i<j<|rules| && Unconditional(rules[i]) ==> rules[i].state!="" && rules[i].state!=rules[j].state)
  }
  function EffectiveProgram<T>(fleet: T,hasOverride: bool,design: T): T { if hasOverride then design else fleet }
  function Commit<T>(prior: T,draft: T,accepted: bool): T { if accepted then draft else prior }
  predicate Schedule(seed: int,count: int,step: int) {
    0<=seed<=2147483647 && 1<=count<=100 && 1<=step<=2147483647 && seed+(count-1)*step<=2147483647
  }
  function Seed(seed: int,step: int,index: nat): int { seed+index*step }
  predicate PairPrefix(a: nat,b: nat,count: nat) { b<=a<=b+1 && a<=count }
  function Pairs(a: nat,b: nat): nat { if a<b then a else b }
  predicate Compatible(saved: string,current: string) { saved==current }
  function Difference(a: int,b: int): int { b-a }
  function TraceRule(traceRound: int,displayRound: int,rule: int): int { if traceRound==displayRound then rule else -1 }

  lemma SeedBounds(seed: int,count: int,step: int,index: nat)
    requires Schedule(seed,count,step) && index<count
    ensures 0<=Seed(seed,step,index)<=2147483647
  {}
  lemma ContinuePair(a: nat,b: nat,count: nat)
    requires PairPrefix(a,b,count) && b<count
    ensures a==b ==> PairPrefix(a+1,b,count)
    ensures a!=b ==> PairPrefix(a,b+1,count)
  {}
  lemma SelfComparison(a: int) ensures Difference(a,a)==0 {}
  lemma TimerReset(r: Runtime,rule: Rule,round: int)
    requires rule.next!=""
    ensures Elapsed(round,Transition(r,rule,round).entered)==0
  {}
  lemma {:isolate_assertions} Witnesses()
    ensures EffectiveTactic(true,5)==0
    ensures EffectiveProgram(7,true,0)==0 && EffectiveProgram(7,false,0)==7
    ensures Commit(4,5,false)==4 && Pairs(1,0)==0 && !Compatible("old","new")
    ensures !Eval(Atom(4,false,15),Observation(1,100,100,-1,3,0))
    ensures Eval(Not(Atom(4,false,15)),Observation(1,100,100,-1,3,0))
    ensures Eval(All(Atom(1,true,2),Atom(2,false,50)),Observation(2,50,100,3,3,1))
    ensures TraceRule(2,1,5)==-1 && Elapsed(3,1)==2
  {}
}
