#include <iostream>
#include <iterator>
#include <list>
#include "bc.hh"

static bool check(Gate::Type type, const char* pattern, bool forced,
                  unsigned lower = 0, unsigned upper = 0)
{
  BC circuit;
  Gate* const x = circuit.new_VAR();
  Gate* const y = circuit.new_VAR();
  std::list<Gate*> children;
  for(const char* p = pattern; *p; ++p) {
    switch(*p) {
    case 'x': children.push_back(x); break;
    case 'y': children.push_back(y); break;
    case 'T': children.push_back(circuit.new_TRUE()); break;
    case 'F': children.push_back(circuit.new_FALSE()); break;
    default: return false;
    }
  }

  Gate* gate;
  if(type == Gate::tEQUIV)
    gate = circuit.new_EQUIV(&children);
  else if(type == Gate::tITE)
    gate = circuit.new_ITE(children.front(), *std::next(children.begin()),
                           children.back());
  else
    gate = circuit.new_CARDINALITY(lower, upper, &children);
  if(!(forced ? circuit.force_true(gate) : circuit.force_false(gate)))
    return forced and lower > upper and !circuit.check_consistency();

  // Compare with all completions of the two independent inputs.
  bool possible = false;
  for(unsigned bits = 0; bits < 4; ++bits) {
    auto value = [bits, x, y](const Gate* child) {
      if(child == x)
        return (bits & 1) != 0;
      if(child == y)
        return (bits & 2) != 0;
      return child->value;
    };
    unsigned count = 0;
    for(const Gate* child : children)
      count += value(child);
    bool result;
    if(type == Gate::tEQUIV)
      result = count == 0 or count == children.size();
    else if(type == Gate::tITE) {
      Gate* const then_child = *std::next(children.begin());
      result = value(value(children.front()) ? then_child : children.back());
    } else
      result = lower <= count and count <= upper;
    if(result == forced)
      possible = true;
  }
  if(circuit.check_consistency() == possible)
    return true;
  std::cerr << "Consistency mismatch: " << pattern << " forced " << forced
            << " bounds " << lower << ',' << upper << '\n';
  return false;
}

int main()
{
  bool ok = true;
  for(bool forced : {false, true}) {
    for(const char* pattern : {"xx", "xxx", "xyx", "xTx"})
      ok &= check(Gate::tEQUIV, pattern, forced);
    for(const char* pattern : {"xFx", "xxT", "xTx", "xxF", "xyx", "xxy"})
      ok &= check(Gate::tITE, pattern, forced);
    ok &= check(Gate::tTHRESHOLD, "xy", forced, 2, 1);
    for(const char* pattern : {"xx", "xxyy", "xyxyy", "TxxyyF"})
      for(unsigned lo = 0; lo <= 6; ++lo)
        for(unsigned hi = lo; hi <= 6; ++hi)
          ok &= check(Gate::tTHRESHOLD, pattern, forced, lo, hi);
  }
  return ok ? 0 : 1;
}
