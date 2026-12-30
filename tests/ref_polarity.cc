#include <initializer_list>
#include "bc.hh"

int main()
{
  for(bool value : {false, true}) {
    BC circuit;
    Gate* const input = circuit.new_VAR();
    Gate* const ref = circuit.new_REF(input);
    if(!(value ? circuit.force_true(ref) : circuit.force_false(ref)))
      return 1;
    if(ref->is_justified())
      return 1;

    circuit.mir();
    if(input->mir_pos != value or input->mir_neg == value or
       !input->determined or input->value != value or !ref->is_justified())
      return 1;
  }
  return 0;
}
