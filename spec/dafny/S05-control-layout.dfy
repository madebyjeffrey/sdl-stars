module S05ControlLayout {
  function Clamp(value: int, lo: int, hi: int): int
    requires lo <= hi
    ensures lo <= Clamp(value, lo, hi) <= hi
  { if value < lo then lo else if value > hi then hi else value }

  function Extent(value: int): int { Clamp(value, 0, 1073741823) }
  function Sum(sizes: seq<nat>): nat
    decreases |sizes|
  { if |sizes| == 0 then 0 else sizes[0] + Sum(sizes[1..]) }
  function Occupied(sizes: seq<nat>, gap: nat): nat {
    Sum(sizes) + (if |sizes| == 0 then 0 else (|sizes|-1)*gap)
  }
  function Origin(sizes: seq<nat>, gap: nat, index: nat): nat
    requires index <= |sizes|
  { Sum(sizes[..index]) + index*gap }
  function Measured(preferred: int, minimum: nat, maximum: nat): int
    requires minimum <= maximum
  { Clamp(preferred, minimum, maximum) }
  function CrossOrigin(available: nat, size: nat, alignment: nat): nat {
    var spare := if available > size then available-size else 0;
    if alignment == 2 then spare else if alignment == 1 then spare/2 else 0
  }
  predicate Included(collapse: bool, live: bool, visible: bool) { !collapse || (live && visible) }
  function ShrinkShare(remove: nat, capacity: nat, childCapacity: nat): nat
    requires childCapacity <= capacity
    requires remove <= capacity
    ensures ShrinkShare(remove, capacity, childCapacity) <= childCapacity
  {
    if capacity == 0 then 0 else
      var product := remove*childCapacity;
      assert product <= capacity*childCapacity by {
        assert (capacity-remove)*childCapacity >= 0;
        assert capacity*childCapacity-product == (capacity-remove)*childCapacity;
      }
      assert product == (product/capacity)*capacity + product%capacity;
      assert product%capacity >= 0;
      assert product/capacity <= childCapacity by {
        if product/capacity > childCapacity {
          assert (product/capacity)*capacity > childCapacity*capacity;
        }
      }
      product/capacity
  }
  function GrowShare(extra: nat, weight: nat, totalWeight: nat, capacity: nat): nat
    requires weight <= totalWeight
  { if totalWeight == 0 then 0 else Clamp(extra*weight/totalWeight, 0, capacity) }
  function ScrollPosition(requested: int, content: nat, viewport: nat): int {
    Clamp(requested, 0, if content > viewport then content-viewport else 0)
  }
  datatype Bars = Bars(horizontal: bool, vertical: bool)
  function NextBars(contentX: nat, contentY: nat, outerX: nat, outerY: nat,
                    barX: nat, barY: nat, previous: Bars): Bars {
    var h := contentX > outerX - (if previous.vertical then barX else 0);
    Bars(h, contentY > outerY - (if h then barY else 0))
  }
  function FitBars(cx: nat, cy: nat, ox: nat, oy: nat, bx: nat, barHeight: nat): Bars {
    var a := NextBars(cx,cy,ox,oy,bx,barHeight,Bars(false,false));
    var b := NextBars(cx,cy,ox,oy,bx,barHeight,a);
    NextBars(cx,cy,ox,oy,bx,barHeight,b)
  }
  function RadioChecks(count: nat, selected: int): seq<bool>
    requires -1 <= selected < count
  { seq(count, i => i == selected) }
  function Step(value: int, delta: int, minimum: int, maximum: int): int
    requires minimum <= value <= maximum
  { Clamp(value+delta, minimum, maximum) }
  function RemovedSelection(count: nat, selected: int, removed: nat): int
    requires removed < count
    requires -1 <= selected < count
  { if selected > removed then selected-1 else if selected >= count-1 then count-2 else selected }
  lemma ScrollBounds(requested: int, content: nat, viewport: nat)
    ensures 0 <= ScrollPosition(requested,content,viewport)
    ensures content <= viewport ==> ScrollPosition(requested,content,viewport) == 0
  {}
  lemma RadioExclusive(count: nat, selected: int, i: nat, j: nat)
    requires -1 <= selected < count && i < count && j < count
    ensures RadioChecks(count,selected)[i] && RadioChecks(count,selected)[j] ==> i == j
  {}
  lemma StepBounds(value: int, delta: int, minimum: int, maximum: int)
    requires minimum <= value <= maximum
    ensures minimum <= Step(value,delta,minimum,maximum) <= maximum
  {}
  lemma Vectors()
    ensures Occupied([],5) == 0 && Occupied([20,30],5) == 55
    ensures Origin([20,30],5,1) == 25
    ensures ScrollPosition(999,500,200) == 300
    ensures FitBars(195,200,200,150,16,16) == Bars(true,true)
    ensures FitBars(10,10,200,150,16,16) == Bars(false,false)
    ensures RemovedSelection(2,0,0) == 0 && RemovedSelection(1,0,0) == -1
    ensures !Included(true,true,false) && Included(false,true,false)
    ensures Step(99,5,0,100) == 100
  {}
}
