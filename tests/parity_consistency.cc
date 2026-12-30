#include <list>
#include "bc.hh"

int main()
{
  for(bool even : {false, true}) {
    for(bool value : {false, true}) {
      BC circuit;
      Gate* const a = circuit.new_VAR();
      Gate* const b = circuit.new_VAR();
      Gate* const one = circuit.new_TRUE();
      auto check = [&](const std::list<Gate*>& operands, bool expected) {
        Gate* const gate = even ? circuit.new_EVEN(&operands)
                                : circuit.new_ODD(&operands);
        if(!(value ? circuit.force_true(gate) : circuit.force_false(gate)))
          return false;
        return circuit.check_consistency() == expected;
      };

      // Check the variable case before adding any inconsistent constraint.
      if(!check({a, b, a, a}, true))
        return 1;
      if(!check({a, a}, value == even))
        return 1;
      if(value == even and !check({a, b, a, b, one}, false))
        return 1;
    }
  }
  return 0;
}
