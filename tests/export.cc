#include <cstdio>
#include <string>
#include "bc.hh"

int main(int argc, char** argv)
{
  if(argc != 2)
    return 1;

  BC circuit;
  Gate* const input = circuit.new_VAR();
  if(!circuit.force_true(input) or circuit.force_false(input) or
     !circuit.is_contradictory())
    return 1;

  const std::string mode(argv[1]);
  if(mode == "check")
    return circuit.check_consistency() ? 1 : 0;
  if(mode == "bc")
    circuit.print(stdout);
  else if(mode == "edimacs")
    circuit.to_edimacs(stdout, true, false);
  else
    return 1;
  return 0;
}
