#include <cstdio>
#include <memory>
#include "bc.hh"

int main()
{
  BC circuit;
  const SimplifyOptions opts;
  circuit.new_TRUE();
  if(!circuit.simplify(opts) or circuit.count_gates() != 0)
    return 1;

  FILE* const fp = std::tmpfile();
  if(!fp)
    return 1;
  circuit.print(fp);
  std::rewind(fp);
  const std::unique_ptr<BC> copy(BC::parse_circuit(fp));
  std::fclose(fp);
  if(!copy or !copy->simplify(opts) or !copy->check_consistency())
    return 1;
  return 0;
}
