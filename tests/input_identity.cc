#include <iostream>
#include <list>
#include "bc.hh"

static bool check(bool circuit_flag, bool option_flag, Gate::Type type)
{
  BC circuit;
  SimplifyOptions opts;
  circuit.preserve_all_solutions = true;
  circuit.may_transform_input_gates = circuit_flag;
  opts.may_transform_input_gates = option_flag;

  Gate* const a = circuit.new_VAR();
  Gate* const b = circuit.new_VAR();
  Gate* const c = circuit.new_VAR();
  Handle first(a), second(b), third(c);
  const std::list<Gate*> inputs = {a, b, c};
  Gate* root;
  switch(type) {
  case Gate::tVAR: root = a; break;
  case Gate::tEVEN: root = circuit.new_EVEN(a, b); break;
  case Gate::tODD: root = circuit.new_ODD(a, b); break;
  case Gate::tEQUIV: root = circuit.new_EQUIV(&inputs); break;
  default: return false;
  }

  if(!circuit.force_true(root) or !circuit.simplify(opts))
    return false;
  return first.get_gate() == a and second.get_gate() == b and
         third.get_gate() == c and a->type == Gate::tVAR and
         b->type == Gate::tVAR and c->type == Gate::tVAR;
}

int main()
{
  for(auto type : {Gate::tVAR, Gate::tEVEN, Gate::tODD, Gate::tEQUIV}) {
    if(!check(false, true, type) or !check(true, false, type) or
       !check(false, false, type)) {
      std::cerr << "Input identity lost for gate type " << type << '\n';
      return 1;
    }
  }
  return 0;
}
