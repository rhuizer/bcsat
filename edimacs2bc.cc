/*
 Copyright (C) 2005 Tommi A. Junttila
 
 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License version 2
 as published by the Free Software Foundation.
 
 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.
 
 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#include <cstdio>
#include <cstring>
#include <cctype>
#include <climits>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include "defs.hh"

using namespace std;

const char *default_program_name = "edimacs2bc";

//const char *VERSION = "version 0.1 (2005-03-09)";

const char *infilename = 0;
FILE *infile = stdin;

const char *outfilename = 0;
FILE *outfile = stdout;

static void usage(FILE * const fp, const char *argv0)
{
  const char *program_name;
  
  program_name = rindex(argv0, '/');
  
  if(program_name) program_name++;
  else program_name = argv0;
  
  if(!*program_name) program_name = default_program_name;
  fprintf(fp, "edimacs2bc, %s\n", BCPACKAGE_VERSION);
  fprintf(fp, "Copyright 2005 Tommi Junttila\n");
  fprintf(fp,
"%s <options> [<circuit file>] [<edimacs file>]\n"
"\n"
"  -v              switch verbose mode on\n"
"  <circuit file>  input edimacs file (if not specified stdin is used)\n"
"  <edimacs file>  output circuit file (if not specified stdout is used)\n"
          ,program_name);
}


static void parse_options(const int argc, const char ** argv)
{
  for(int i = 1; i < argc; i++) {
    if(strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "-verbose") == 0)
      verbose = true;
    else if(argv[i][0] == '-') {
      fprintf(stderr, "unknown command line argument `%s'\n", argv[i]);
      usage(stderr, argv[0]);
      exit(1);
    }
    else {
      if(infile != stdin) {
	if(outfilename) {
	  fprintf(stderr, "too many file arguments\n");
	  usage(stderr, argv[0]);
	  exit(1);
	}
	outfilename = argv[i];
      }
      else {
	infilename = argv[i];
	infile = fopen(argv[i], "r");
	if(!infile) {
	  fprintf(stderr, "cannot open `%s' for input\n", argv[i]);
	  exit(1); }
      }
    }
  }
}


static unsigned int line_num = 1;

static void require_space(const int c)
{
  if(!isspace(c)) {
    fprintf(stderr, "Error at line %u: expected whitespace\n", line_num);
    exit(1);
  }
  if(c == '\n')
    ++line_num;
}

static int read_int(FILE * const fp)
{
  int n = 0;
  int sign = 1;
  int c;
  c = getc(fp);
  while(isspace(c) && c != EOF)
    {
      if(c == '\n') line_num++;
      c = getc(fp);
    }
  if(c == '-')
    {
      sign = -1;
      c = getc(fp);
    }
  if(!isdigit(c))
    {
      fprintf(stderr, "Error at line %u\n", line_num);
      exit(1);
    }
  while(isdigit(c))
    {
      /* Literal magnitudes must also fit in int after abs(). */
      const int digit = c - '0';
      if(n > (INT_MAX - digit) / 10) {
        fprintf(stderr, "Error at line %u: integer out of range\n", line_num);
        exit(1);
      }
      n = n * 10 + digit;
      c = getc(fp);
    }
  if(c != EOF)
    require_space(c);
  return n * sign;
}



struct EdimacsGate {
  int type;
  int bound;
  vector<int> literals;

  bool impossible_atleast() const
  {
    return type == 13 and static_cast<size_t>(bound) > literals.size() - 1;
  }
};

static bool acyclic(const vector<EdimacsGate>& gates,
                    const unordered_map<int, size_t>& definitions)
{
  /* As in BC::get_top_down_ordering, remove gates with no parents.
   * Index by record, not by the potentially sparse variable numbers. */
  vector<size_t> parents(gates.size(), 0);
  for(const EdimacsGate& gate : gates)
    for(size_t i = 1; i < gate.literals.size(); ++i) {
      const auto child = definitions.find(abs(gate.literals[i]));
      if(child != definitions.end())
        ++parents[child->second];
    }

  vector<size_t> ready;
  for(size_t i = 0; i < gates.size(); ++i)
    if(!parents[i])
      ready.push_back(i);

  for(size_t i = 0; i < ready.size(); ++i) {
    const vector<int>& literals = gates[ready[i]].literals;
    for(size_t j = 1; j < literals.size(); ++j) {
      const auto child = definitions.find(abs(literals[j]));
      if(child != definitions.end() and --parents[child->second] == 0)
        ready.push_back(child->second);
    }
  }
  return ready.size() == gates.size();
}

int main(const int argc, const char **argv)
{
  vector<EdimacsGate> gates;
  unordered_map<int, size_t> definitions;
  set<int> unmentioned;
  int nof_vars = 0;

  if(stderr_aliases_input(argc, argv))
    return 1;
  parse_options(argc, argv);
  verbstr = output_diagnostics(infile, outfilename);
  if(!verbstr)
    return 1;
  
  if(verbose) {
    fprintf(verbstr, "parsing from %s\n", infilename?infilename:"stdin");
    fflush(verbstr); }

  while(true)
    {
      int c = getc(infile);

      if(c == 'c')
	{
	  /* A bc2edimacs mapping may be the only mention of a free input.
	   * Look for the suffix since quoted names can contain spaces. */
	  string comment;
	  while((c = getc(infile)) != '\n' and c != EOF)
	    comment += static_cast<char>(c);
	  const size_t arrow = comment.rfind(" <-> ");
	  if(arrow != string::npos) {
	    istringstream fields(comment.substr(arrow + 5));
	    int literal;
	    char extra;
	    if(fields >> literal and !(fields >> extra) and
	       literal != 0 and literal != INT_MIN)
	      unmentioned.insert(abs(literal));
	  }
	  if(c == '\n') line_num++;
	  continue;
	}
      if(c == 'p')
	{
	  /* Problem definition line */
	  char format[7];
	  require_space(getc(infile));
	  if(fscanf(infile, "%6s", format) != 1 or strcmp(format, "noncnf"))
	    {
	      fprintf(stderr, "Error at line %u\n", line_num);
	      exit(1);
	    }
	  require_space(getc(infile));
	  nof_vars = read_int(infile);
	  if(nof_vars <= 0)
	    {
	      fprintf(stderr, "Error at line %u\n", line_num);
	      exit(1);
	    }
	  break;
	}
      fprintf(stderr, "Error at line %u\n", line_num);
      exit(1);
    }
  
  /*
   * Read gate definitions
   */
  while(true)
    {
      /* Read leading spaces and detect EOF */
      int c = getc(infile);
      while(isspace(c) && c != EOF)
	{
	  if(c == '\n') line_num++;
	  c = getc(infile);
	}
      if(c == EOF)
	break;
      ungetc(c, infile);

      const int type = read_int(infile);
      if(type < 1 or type > 15) {
        fprintf(stderr, "Error at line %u: unknown gate type %d\n",
                line_num, type);
        return 1;
      }
      const int nof_parameters = read_int(infile);
      if(nof_parameters != (type >= 13 ? 1 : -1)) {
        fprintf(stderr, "Error at line %u: invalid parameter count\n",
                line_num);
        return 1;
      }
      const int bound = nof_parameters == 1 ? read_int(infile) : 0;
      if(bound < 0) {
        fprintf(stderr, "Error at line %u: negative bound\n", line_num);
        return 1;
      }

      gates.push_back({type, bound, {}});
      vector<int>& IOs = gates.back().literals;
      int IO = read_int(infile);
      while(IO != 0)
	{
	  if(abs(IO) > nof_vars) {
	    fprintf(stderr, "Error at line %u: literal %d out of range\n",
	            line_num, IO);
	    return 1;
	  }
	  IOs.push_back(IO);
	  IO = read_int(infile);
	}

      /* The first literal is the output, including for variadic gates. */
      if(IOs.empty() or (type <= 2 and IOs.size() != 1) or
         (type == 3 and IOs.size() != 2) or
         (type == 10 and IOs.size() != 3) or
         (type == 12 and IOs.size() != 4)) {
        fprintf(stderr, "Error at line %u: invalid gate arity\n", line_num);
        return 1;
      }
      /* Folding this gate may remove the only uses of an input. */
      if(gates.back().impossible_atleast()) {
        for(size_t i = 1; i < IOs.size(); ++i)
          unmentioned.insert(abs(IOs[i]));
      }
      const int output = abs(IOs.front());
      if(!definitions.emplace(output, gates.size() - 1).second) {
        fprintf(stderr, "Error at line %u: gate %d defined twice\n",
                line_num, output);
        return 1;
      }
    }
  if(ferror(infile)) {
    fprintf(stderr, "Error reading input at line %u\n", line_num);
    return 1;
  }

  if(!definitions.count(nof_vars)) {
    fprintf(stderr, "Error: undefined output gate %d\n", nof_vars);
    return 1;
  }
  if(!acyclic(gates, definitions)) {
    fprintf(stderr, "Error: circuit has a cycle\n");
    return 1;
  }

  /* Do not truncate the destination until the entire input has parsed. */
  outfile = open_output(infile, outfilename);
  if(!outfile) {
    fprintf(stderr, "cannot open `%s' for output\n",
            outfilename ? outfilename : "stdout");
    return 1;
  }

  fprintf(outfile, "BC1.0\n");
  for(const EdimacsGate& gate : gates)
    {
      const int type = gate.type;
      const int bound = gate.bound;
      const vector<int>& IOs = gate.literals;
      unmentioned.erase(abs(IOs[0]));

      /* BC1.0 requires nonempty operand lists. ATLEAST also handles
       * impossible bounds in its own case below. */
      if(IOs.size() == 1 and type >= 4 and type != 13) {
        const bool value = type == 4 or type == 7 or type == 9 or
                           type == 11 or type == 14 or
                           (type == 15 and bound == 0);
        fprintf(outfile, "g%d := %s%c;\n", abs(IOs[0]),
                IOs[0] > 0 ? "" : "~", value ? 'T' : 'F');
        continue;
      }

      switch(type)
	{
	case 1:
	  {
	    /* FALSE */
	    fprintf(outfile, "g%d := %sF;\n", abs(IOs[0]), (IOs[0]>0)?"":"~");
	    break;
	  }
	case 2:
	  {
	    /* TRUE */
	    fprintf(outfile, "g%d := %sT;\n", abs(IOs[0]), (IOs[0]>0)?"":"~");
	    break;
	  }
	case 3:
	  {
	    /* NOT */
	    fprintf(outfile, "g%d := %sNOT(", abs(IOs[0]), (IOs[0]>0)?"":"~");
	    fprintf(outfile, "%sg%d", (IOs[1]>0)?"":"~", abs(IOs[1]));
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 4:
	  {
	    /* AND */
	    fprintf(outfile, "g%d := %sAND(", abs(IOs[0]), (IOs[0]>0)?"":"~");
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 5:
	  {
	    /* NAND */
	    fprintf(outfile, "g%d := %s~AND(", abs(IOs[0]), (IOs[0]>0)?"":"~");
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 6:
	  {
	    /* OR */
	    fprintf(outfile, "g%d := %sOR(", abs(IOs[0]), (IOs[0]>0)?"":"~");
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 7:
	  {
	    /* NOR */
	    fprintf(outfile, "g%d := %s~OR(", abs(IOs[0]), (IOs[0]>0)?"":"~");
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 8:
	  {
	    /* XOR */
	    fprintf(outfile, "g%d := %sODD(", abs(IOs[0]), (IOs[0]>0)?"":"~");
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 9:
	  {
	    /* XNOR */
	    fprintf(outfile, "g%d := %sEVEN(", abs(IOs[0]), (IOs[0]>0)?"":"~");
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 10:
	  {
	    /* IMPLIES */
	    fprintf(outfile, "g%d := %sIMPLY(",abs(IOs[0]),(IOs[0]>0)?"":"~");
	    fprintf(outfile, "%sg%d", (IOs[1]>0)?"":"~", abs(IOs[1]));
	    fprintf(outfile, ",");
	    fprintf(outfile, "%sg%d", (IOs[2]>0)?"":"~", abs(IOs[2]));
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 11:
	  {
	    /* IFF */
	    fprintf(outfile, "g%d := %sEQUIV(",abs(IOs[0]),(IOs[0]>0)?"":"~");
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 12:
	  {
	    /* ITE */
	    fprintf(outfile, "g%d := %sITE(",abs(IOs[0]),(IOs[0]>0)?"":"~");
	    fprintf(outfile, "%sg%d", (IOs[1]>0)?"":"~", abs(IOs[1]));
	    fprintf(outfile, ",");
	    fprintf(outfile, "%sg%d", (IOs[2]>0)?"":"~", abs(IOs[2]));
	    fprintf(outfile, ",");
	    fprintf(outfile, "%sg%d", (IOs[3]>0)?"":"~", abs(IOs[3]));
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 13:
	  {
	    /* ATLEAST */
	    const size_t arity = IOs.size() - 1;
	    if(arity == 0 or gate.impossible_atleast()) {
	      const bool value = (bound == 0) == (IOs[0] > 0);
	      fprintf(outfile, "g%d := %s;\n", abs(IOs[0]), value?"T":"F");
	      continue;
	    }
	    fprintf(outfile, "g%d := %s[%d,%zu](",
		    abs(IOs[0]), (IOs[0]>0)?"":"~",
		    bound, arity);
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 14:
	  {
	    /* ATMOST */
	    fprintf(outfile, "g%d := %s[0,%d](",
		    abs(IOs[0]), (IOs[0]>0)?"":"~",
		    bound);
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	case 15:
	  {
	    /* COUNT */
	    fprintf(outfile, "g%d := %s[%d,%d](",
		    abs(IOs[0]), (IOs[0]>0)?"":"~",
		    bound, bound);
	    const char *sep = "";
	    for(unsigned int i = 1; i < IOs.size(); i++)
	      {
		fprintf(outfile, "%s", sep); sep = ",";
		fprintf(outfile, "%sg%d", (IOs[i]>0)?"":"~", abs(IOs[i]));
	    }
	    fprintf(outfile, ");\n");
	    break;
	  }
	}

      for(size_t i = 1; i < IOs.size(); ++i)
        unmentioned.erase(abs(IOs[i]));
    }

  /* BC1.0 infers referenced inputs, but not isolated ones. */
  for(int input : unmentioned)
    if(input < nof_vars)
      fprintf(outfile, "g%d;\n", input);
  fprintf(outfile, "ASSIGN g%d;\n", nof_vars);

  if(infilename) fclose(infile);

  return close_output(outfile, outfilename);
}


