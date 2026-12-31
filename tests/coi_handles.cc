#include "bc.hh"

int main()
{
  Handle kept(nullptr);
  {
    BC circuit;
    Gate* const input = circuit.new_VAR();
    kept.change_gate(input);
    if(!circuit.force_true(input))
      return 1;

    Handle removed(circuit.new_VAR());
    Handle copy(removed);
    circuit.destructive_coi();
    if(!removed.is_null() or !copy.is_null() or kept.get_gate() != input or
       circuit.count_gates() != 1)
      return 1;

    removed.change_gate(input);
    if(removed.get_gate() != input)
      return 1;
  }
  return kept.is_null() ? 0 : 1;
}
