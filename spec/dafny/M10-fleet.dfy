include "S06-shared-state.dfy"
include "S01-orders.dfy"
include "S04-arithmetic.dfy"

module M10Fleet {
  import opened S04Arithmetic
  // Valid current game domain, not a decoder accepting corrupt negative cargo.
  predicate CanSplit(boats: nat,fleets: nat) requires fleets<=512 { boats>1 && fleets!=512 }
  predicate CanSplitAll(boats: nat,fleets: nat) requires fleets<=512 { boats>1 && boats-1+fleets<=512 }
  datatype Stack = Stack(destination: nat,source: nat)
  function Merge(dst: nat,src: nat): Stack
    requires dst<=32767 && src<=32767
  { var moved := Min(src,32767-dst); Stack(dst+moved,src-moved) }
  function NoHeal(destination: bool,source: bool): bool { destination || source }
  function Transfer(request: nat,stock: nat,free: nat,fPermitted: bool): int {
    if !fPermitted then 0 else Min(request,Min(stock,free))
  }
  datatype Balance = Balance(source: nat,destination: nat)
  function Move(b: Balance,request: nat,free: nat,fPermitted: bool): Balance {
    var amount := Transfer(request,b.source,free,fPermitted);
    Balance(b.source-amount,b.destination+amount)
  }
  function Finish(prior: Balance,working: Balance,fAccept: bool): Balance { if fAccept then working else prior }
  datatype Waypoint = Waypoint(x: int,y: int,task: int)
  predicate SamePoint(a: Waypoint,b: Waypoint) { a.x==b.x && a.y==b.y }
  function Delete(q: seq<Waypoint>,i: nat): seq<Waypoint>
    requires 0<i<|q|
  { var reduced := q[..i]+q[i+1..];
    if i<|reduced| && SamePoint(reduced[i-1],reduced[i]) then reduced[..i]+reduced[i+1..] else reduced }
  function Recycle(q: seq<Waypoint>,i: nat,fRepeat: bool): seq<Waypoint>
    requires i<|q|
  { var tail := q[..i]+q[i+1..];
    if fRepeat && i!=86 && |q|!=2 && !SamePoint(q[|q|-1],q[i]) then tail+[q[i]] else tail }
  // Each rate is the design's active mass times its engine efficiency.
  function Efficiency(base: nat,fIFE: bool): nat { base-(if fIFE then base*15/100 else 0) }
  function EngineEfficiency(base: nat,fIFE: bool,fUnderEngined: bool): nat {
    if fUnderEngined then 99999 else Efficiency(base,fIFE)
  }
  function FuelTerm(mass: nat,efficiency: nat,distance: nat): nat { mass*efficiency*distance/2000 }
  function FuelTenths(rates: seq<nat>,distance: nat): nat
    decreases |rates|
  { if |rates|==0 then 0 else FuelTerm(rates[0],1,distance)+FuelTenths(rates[1..],distance) }
  function FuelTotal(terms: nat): nat { (terms+9)/10 }
  function FuelLimit(): nat { 2147483647 }
  function SaturatedFuelQuote(amount: nat): nat { Min(amount,FuelLimit()) }

  lemma FuelCostMonotone(rates: seq<nat>,near: nat,far: nat)
    requires near<=far
    ensures FuelTenths(rates,near)<=FuelTenths(rates,far)
  {
    if |rates|!=0 {
      FuelCostMonotone(rates[1..],near,far);
      assert rates[0]*near<=rates[0]*far;
    }
  }
  lemma RoundedAffordability(terms: nat,fuel: nat)
    ensures FuelTotal(terms)<=fuel <==> terms<=fuel*10
  {}
  lemma ZeroDistanceCostsNothing(rates: seq<nat>)
    ensures FuelTenths(rates,0)==0
  {
    if |rates|!=0 { ZeroDistanceCostsNothing(rates[1..]); }
  }
  function SearchRange(rates: seq<nat>,fuel: nat,low: nat,high: nat): nat
    requires low<=high<=FuelLimit()
    requires FuelTenths(rates,low)<=fuel*10
    requires high==FuelLimit() || FuelTenths(rates,high+1)>fuel*10
    ensures low<=SearchRange(rates,fuel,low,high)<=high
    ensures FuelTenths(rates,SearchRange(rates,fuel,low,high))<=fuel*10
    ensures SearchRange(rates,fuel,low,high)==FuelLimit() ||
      FuelTenths(rates,SearchRange(rates,fuel,low,high)+1)>fuel*10
    decreases high-low
  {
    if low==high then low else
    var mid := (low+high+1)/2;
    if FuelTenths(rates,mid)<=fuel*10 then SearchRange(rates,fuel,mid,high)
    else SearchRange(rates,fuel,low,mid-1)
  }
  function Range(rates: seq<nat>,fuel: nat): nat
    ensures FuelTenths(rates,2000)==0 ==> Range(rates,fuel)==1000000000
    ensures FuelTenths(rates,2000)!=0 ==> FuelTenths(rates,Range(rates,fuel))<=fuel*10
    ensures FuelTenths(rates,2000)!=0 && Range(rates,fuel)<FuelLimit() ==>
      FuelTenths(rates,Range(rates,fuel)+1)>fuel*10
  {
    if FuelTenths(rates,2000)==0 then 1000000000 else
    ZeroDistanceCostsNothing(rates);
    SearchRange(rates,fuel,0,FuelLimit())
  }
  lemma RangeWitness(rates: seq<nat>,fuel: nat,distance: nat)
    requires FuelTenths(rates,2000)!=0 && distance<FuelLimit()
    requires FuelTenths(rates,distance)<=fuel*10<FuelTenths(rates,distance+1)
    ensures Range(rates,fuel)==distance
  {
    var selected := Range(rates,fuel);
    if selected<distance { FuelCostMonotone(rates,selected+1,distance); }
    if selected>distance { FuelCostMonotone(rates,distance+1,selected); }
  }

  function MineFuelBeforeLoss(rates: seq<nat>,available: nat,priorDistance: nat,hitDistance: nat): nat {
    Max(0,available-SaturatedFuelQuote(FuelTotal(FuelTenths(rates,priorDistance+hitDistance))))
  }
  lemma MineDebitConservesFuel(rates: seq<nat>,available: nat,priorDistance: nat,hitDistance: nat)
    ensures MineFuelBeforeLoss(rates,available,priorDistance,hitDistance)+
      Min(available,SaturatedFuelQuote(FuelTotal(FuelTenths(rates,priorDistance+hitDistance))))==available
  {}

  // Geometric distance, per-year gains and usable depot checks are caller inputs.
  datatype FuelLeg = FuelLeg(years: nat,direct: nat,first: nat,tail: nat,gain: nat,fRefuel: bool)
  function LegFuelQuote(leg: FuelLeg): nat {
    if leg.years<=1 then leg.direct else
    var gross := Max(leg.direct,leg.first*(leg.years-1)+leg.tail);
    if leg.gain==0 then gross
    else if leg.first<=leg.gain then leg.first
    else Min(gross,leg.first+(leg.first-leg.gain)*(leg.years-1))
  }
  function RoutePeak(legs: seq<FuelLeg>,current: nat): nat
    decreases |legs|
  {
    if |legs|==0 then current else
    var required := current+LegFuelQuote(legs[0]);
    Max(required,RoutePeak(legs[1..],if legs[0].fRefuel then 0 else required))
  }
  function RouteFuelQuote(legs: seq<FuelLeg>): nat
    ensures RouteFuelQuote(legs)<=FuelLimit()
  { SaturatedFuelQuote(RoutePeak(legs,0)) }

  lemma MergeConserves(dst: nat,src: nat)
    requires dst<=32767 && src<=32767
    ensures Merge(dst,src).destination+Merge(dst,src).source==dst+src
    ensures Merge(dst,src).destination<=32767
  {}
  lemma TransferConserves(b: Balance,q: nat,free: nat,f: bool)
    ensures Move(b,q,free,f).source+Move(b,q,free,f).destination==b.source+b.destination
    ensures 0<=Move(b,q,free,f).destination-b.destination<=free
  {}
  lemma OriginSurvives(q: seq<Waypoint>,i: nat)
    requires 0<i<|q|
    ensures |Delete(q,i)|>=1 && Delete(q,i)[0]==q[0]
  {}
  lemma {:isolate_assertions} AcceptanceVectors()
    ensures CanSplit(2,511) && !CanSplit(2,512)
    ensures CanSplitAll(3,510) && !CanSplitAll(4,510)
    ensures Merge(32000,1000)==Stack(32767,233)
    ensures Move(Balance(100,20),90,30,true)==Balance(70,50)
    ensures Move(Balance(100,20),90,30,false)==Balance(100,20)
    ensures Delete([Waypoint(1,1,0),Waypoint(2,2,0),Waypoint(1,1,1)],1)==[Waypoint(1,1,0)]
    ensures EngineEfficiency(100,true,false)==85 && EngineEfficiency(100,true,true)==99999
    ensures FuelTotal(1)==1 && Range([],100)==1000000000
  {
    assert Delete([Waypoint(1,1,0),Waypoint(2,2,0),Waypoint(1,1,1)],1)==[Waypoint(1,1,0)];
    assert EngineEfficiency(100,true,false)==85 && EngineEfficiency(100,true,true)==99999;
    assert FuelTotal(1)==1;
    assert Range([],100)==1000000000;
  }
  lemma {:isolate_assertions} FuelVectors()
    ensures Range([1978],0)==1 && Range([1978],1)==11
    ensures MineFuelBeforeLoss([3700,13000],1200,0,6)==1195
    ensures RouteFuelQuote([FuelLeg(10,FuelLimit(),241200432,60300108,200,false)])==FuelLimit()
    ensures RouteFuelQuote([FuelLeg(1,1200000000,0,0,0,false), FuelLeg(1,1200000000,0,0,0,false)])==FuelLimit()
    ensures RouteFuelQuote([FuelLeg(1,1200000000,0,0,0,true), FuelLeg(1,1200000000,0,0,0,false)])==1200000000
  {
    RangeWitness([1978],0,1);
    RangeWitness([1978],1,11);
  }
}
