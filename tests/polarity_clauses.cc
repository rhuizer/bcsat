#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <list>
#include <new>
#include <vector>
#include "bc.hh"

static bool check(bool positive)
{
  BC circuit;
  Gate* const a = circuit.new_VAR();
  Gate* const b = circuit.new_VAR();
  Gate* const d = circuit.new_VAR();
  Gate* const inner = circuit.new_OR(a, b);
  circuit.mir_compute_polarity_information();

  // Construct a gate after the reset, in storage with stale polarity marks.
  alignas(Gate) unsigned char storage[sizeof(Gate)];
  std::memset(storage, 1, sizeof(storage));
  Gate* const root = new(storage) Gate(Gate::tAND, inner, d);
  root->mir_propagate_polarity(positive);
  a->temp = 1;
  b->temp = 2;
  d->temp = 3;
  inner->temp = 4;
  root->temp = 5;
  std::list<std::vector<int>*> clauses, child_clauses;
  root->cnf_get_clauses_polarity(clauses, false);
  inner->cnf_get_clauses_polarity(child_clauses, false);
  clauses.splice(clauses.end(), child_clauses);
  root->~Gate();

  // Project away the auxiliary OR variable with the root fixed.
  bool ok = true;
  for(unsigned bits = 0; bits < 8; ++bits) {
    const bool expected = (bits & 3) and (bits & 4);
    bool possible = false;
    for(bool aux : {false, true}) {
      const unsigned row = bits | (aux << 3) | (positive << 4);
      const auto value = [row](int lit) {
        const bool bit = (row >> (std::abs(lit) - 1)) & 1u;
        return lit > 0 ? bit : !bit;
      };
      bool satisfied = true;
      for(const auto* clause : clauses)
        satisfied &= std::any_of(clause->begin(), clause->end(), value);
      possible |= satisfied;
    }
    if(possible != (expected == positive))
      ok = false;
  }
  for(auto* clause : clauses)
    delete clause;
  return ok;
}

int main()
{
  return check(true) and check(false) ? 0 : 1;
}
