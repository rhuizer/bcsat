#include <cstdio>
#include <memory>
#include <string>
#include "bc.hh"

int main(int argc, char** argv)
{
  std::unique_ptr<BC> circuit;
  if(argc == 3 or argc == 4) {
    circuit.reset(BC::parse_circuit(argv[2]));
    if(!circuit)
      return 1;
    if(argc == 4) {
      const std::string action(argv[3]);
      if(action == "conflict") {
        const SimplifyOptions opts;
        if(circuit->simplify(opts) or !circuit->is_contradictory() or
           circuit->check_consistency() or circuit->simplify(opts))
          return 1;
      } else if(action == "mir") {
        circuit->mir();
        if(!circuit->check_consistency())
          return 1;
      } else
        return 1;
    }
  } else if(argc == 2) {
    circuit.reset(new BC);
    Gate* const input = circuit->new_VAR();
    if(!circuit->force_true(input) or circuit->force_false(input) or
       !circuit->is_contradictory())
      return 1;
  } else
    return 1;

  const std::string mode(argv[1]);
  if(mode == "check")
    return circuit->check_consistency() ? 1 : 0;
  if(mode == "bc")
    circuit->print(stdout);
  else if(mode == "edimacs")
    circuit->to_edimacs(stdout, true, false);
  else
    return 1;
  return 0;
}
