#include <cstdio>
#include <memory>
#include <string>
#include "bc.hh"

int main(int argc, char** argv)
{
  if(argc < 2 or argc > 4)
    return 1;
  const std::string mode(argv[1]);
  std::unique_ptr<BC> circuit;
  if(argc >= 3) {
    circuit.reset(BC::parse_circuit(argv[2]));
    if(!circuit)
      return 1;
    if(argc == 4) {
      const std::string action(argv[3]);
      if(action == "mir") {
        circuit->mir();
        if(!circuit->check_consistency())
          return 1;
      } else {
        const SimplifyOptions opts;
        bool consistent;
        if(action == "conflict")
          consistent = circuit->simplify(opts);
        else if(action == "share")
          consistent = circuit->share();
        else if(action == "normalize")
          consistent = mode == "bc" ? circuit->cnf_normalize()
                                    : circuit->edimacs_normalize();
        else
          return 1;
        if(consistent or !circuit->is_contradictory() or
           circuit->check_consistency() or circuit->simplify(opts))
          return 1;
        for(Gate* gate = circuit->first_gate; gate; gate = gate->next)
          if(gate->type == Gate::tDELETED or gate->in_pstack)
            return 1;
      }
    }
  } else {
    circuit.reset(new BC);
    Gate* const input = circuit->new_VAR();
    if(!circuit->force_true(input) or circuit->force_false(input) or
       !circuit->is_contradictory())
      return 1;
  }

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
