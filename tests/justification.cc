#include <initializer_list>
#include "bc.hh"

int main()
{
  for(bool value : {false, true}) {
    BC circuit;
    Gate* const x = circuit.new_VAR();
    Gate* const t = circuit.new_TRUE();
    Gate* const f = circuit.new_FALSE();
    Gate* const gates[] = {
      circuit.new_AND(x, f), circuit.new_AND(t, t),
      circuit.new_OR(x, t), circuit.new_OR(f, f),
      circuit.new_NOT(t), circuit.new_NOT(f)
    };
    const bool results[] = {false, true, true, false, false, true};
    unsigned int i = 0;
    for(Gate* gate : gates) {
      if(!(value ? circuit.force_true(gate) : circuit.force_false(gate)))
        return 1;
      if(gate->is_justified() != (results[i] == value))
        return 1;
      ++i;
    }
  }
  return 0;
}
