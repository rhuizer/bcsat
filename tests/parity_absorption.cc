#include <iostream>
#include "bc.hh"

static bool check(SimplifyOptions::ChildAbsorb mode, bool even, unsigned bits)
{
  BC circuit;
  circuit.preserve_all_solutions = true;
  Gate* inputs[] = {circuit.new_VAR(), circuit.new_VAR(),
                    circuit.new_VAR(), circuit.new_VAR()};
  Gate* const left = circuit.new_EVEN(inputs[0], inputs[1]);
  Gate* const right = circuit.new_EVEN(inputs[2], inputs[3]);
  Handle output(even ? circuit.new_EVEN(left, right)
                     : circuit.new_ODD(left, right));

  SimplifyOptions opts;
  opts.absorb_children = mode;
  if(!circuit.simplify(opts) or output.get_gate()->nof_children() != 4)
    return false;

  // Assign only after absorption. The two inner inversions cancel.
  bool expected = even;
  for(unsigned i = 0; i < 4; ++i) {
    const bool bit = (bits >> i) & 1u;
    expected ^= bit;
    if(!(bit ? circuit.force_true(inputs[i]) : circuit.force_false(inputs[i])))
      return false;
  }
  return output.get_gate()->evaluate() and output.get_gate()->value == expected;
}

int main()
{
  for(auto mode : {SimplifyOptions::CHILDABSORB_UNSHARED,
                   SimplifyOptions::CHILDABSORB_ALL})
    for(bool even : {false, true})
      for(unsigned bits = 0; bits < 16; ++bits)
        if(!check(mode, even, bits)) {
          std::cerr << (even ? "EVEN" : "ODD") << " absorption failed for "
                    << "input mask " << bits << " in mode " << mode << '\n';
          return 1;
        }
  return 0;
}
