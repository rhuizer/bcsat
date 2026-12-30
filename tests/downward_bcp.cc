#include <iostream>
#include "bc.hh"

static bool check(bool conjunction, bool conflict)
{
  BC circuit;
  circuit.preserve_all_solutions = true;
  Gate* const a = circuit.new_VAR();
  Gate* const b = circuit.new_VAR();
  Gate* const root = conjunction ? circuit.new_AND(a, b) : circuit.new_OR(a, b);
  if(!(conjunction ? circuit.force_true(root) : circuit.force_false(root)))
    return false;
  if(conflict and
     !(conjunction ? circuit.force_false(b) : circuit.force_true(b)))
    return false;

  SimplifyOptions opts;
  opts.constant_folding = false;
  opts.may_transform_input_gates = false;
  const bool ok = circuit.simplify(opts);
  if(conflict)
    return !ok;
  return ok and a->determined and b->determined and
         a->value == conjunction and b->value == conjunction;
}

int main()
{
  for(bool conjunction : {false, true})
    for(bool conflict : {false, true})
      if(!check(conjunction, conflict)) {
        std::cerr << (conjunction ? "AND" : "OR")
                  << " failed to propagate to the second input, conflict="
                  << conflict << '\n';
        return 1;
      }
  return 0;
}
