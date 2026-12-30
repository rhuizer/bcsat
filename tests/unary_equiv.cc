#include <list>
#include "bc.hh"

int main()
{
  for(bool value : {false, true}) {
    BC circuit;
    const std::list<Gate*> children = {circuit.new_VAR()};
    Gate* const gate = circuit.new_EQUIV(&children);
    if(!(value ? circuit.force_true(gate) : circuit.force_false(gate)))
      return 1;
    if(circuit.check_consistency() != value or circuit.cnf_normalize() != value)
      return 1;
  }
  return 0;
}
