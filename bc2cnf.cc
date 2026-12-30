/*
 Copyright (C) 2003-2015 Tommi Junttila
 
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
#include <cstdarg>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "defs.hh"
#include "bc.hh"

const char *default_program_name = "bc2cnf";

const char *infilename = 0;
FILE *infile = stdin;

const char *outfilename = 0;
FILE *outfile = stdout;

/* Default options */
static bool opt_cnf_notless = true;
static bool opt_cnf_polarity = false;
static bool opt_cnf_permute = false;
static unsigned int opt_cnf_permute_seed = 0;
static bool opt_perform_simplifications = true;
static bool opt_preserve_all_solutions = false;
static bool opt_print_input_gates = false;
static bool opt_output_xcnf = false;
static SimplifyOptions simplify_opts;

static void
usage(FILE* const fp, const char* argv0)
{
  const char *program_name;
  
  program_name = rindex(argv0, '/');
  
  if(program_name) program_name++;
  else program_name = argv0;
  
  if(!*program_name) program_name = default_program_name;
  fprintf(fp, "bc2cnf, %s\n", BCPACKAGE_VERSION);
  fprintf(fp, "Copyright 2003-2009 Tommi Junttila\n");
  fprintf(fp,
"%s <options> [<circuit file>] [<cnf file>]\n"
"\n"
"  -v              switch verbose mode on\n"
"  -all            preserve all solutions (default: preserve satisfiability)\n"
"  -nosimplify     disable simplifications and cone-of-influence reduction\n"
"  -nocoi          do not perform final cone of influence\n"
"  -nots           perform an unoptimized CNF-translation with NOT-gates\n"
"  -polarity_cnf   use polarity exploiting CNF translation\n"
"  -permute_cnf=s  permute CNF variables with seed s\n"
"  -xcnf           output xcnf (dimacs CNF with xor clauses)\n"
"  -print_inputs   print input gate names\n"
"  <circuit file>  input circuit file (if not specified, stdin is used)\n"
"  <cnf file>      output cnf file (if not specified, stdout is used)\n"
          ,program_name);
}


static void
parse_options(const int argc, const char** argv)
{
  const char permute[] = "-permute_cnf=";
  const size_t prefix_length = sizeof(permute) - 1;

  /* Set default options */
  simplify_opts.use_coi = true;
#ifdef DEVELOPEMENT
  simplify_opts.absorb_children = SimplifyOptions::CHILDABSORB_NONE;
#endif

  for(int i = 1; i < argc; i++) {
    if(strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "-verbose") == 0)
      verbose = true;
    else if(strcmp(argv[i], "-polarity_cnf") == 0)
      opt_cnf_polarity = true;
    else if(strncmp(argv[i], permute, prefix_length) == 0 and
            parse_unsigned(argv[i] + prefix_length, opt_cnf_permute_seed))
      opt_cnf_permute = true;
    else if(strcmp(argv[i], "-all") == 0)
      opt_preserve_all_solutions = true;
    else if(strcmp(argv[i], "-nosimplify") == 0)
      {
        opt_perform_simplifications = false;
        simplify_opts.use_coi = false;
      }
    else if(strcmp(argv[i], "-nocoi") == 0)
      simplify_opts.use_coi = false;
    else if(strcmp(argv[i], "-nots") == 0)
      opt_cnf_notless = false;
    else if(strcmp(argv[i], "-xcnf") == 0)
      opt_output_xcnf = true;
    else if(strcmp(argv[i], "-print_inputs") == 0)
      opt_print_input_gates = true;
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

static bool
same_file(const struct stat& a, const struct stat& b)
{
  return a.st_dev == b.st_dev and a.st_ino == b.st_ino;
}

static FILE*
open_output()
{
  /* Check the opened files before truncating, including hard links. */
  const int fd = open(outfilename, O_WRONLY | O_CREAT, 0666);
  if(fd < 0)
    return 0;

  FILE* const fp = fdopen(fd, "w");
  if(!fp) {
    close(fd);
    return 0;
  }

  struct stat input, output, stream;
  if(fstat(fileno(infile), &input) != 0 or fstat(fd, &output) != 0) {
    fclose(fp);
    return 0;
  }
  if(!S_ISREG(output.st_mode))
    return fp;
  if(same_file(input, output)) {
    fprintf(stderr, "input and output refer to the same file\n");
    fclose(fp);
    return 0;
  }
  /* A destination shared with stdout must retain its offset and append
   * mode. Reuse the stream even if open created a separate file offset. */
  if(fd != STDOUT_FILENO and fstat(STDOUT_FILENO, &stream) == 0 and
     same_file(output, stream)) {
    fclose(fp);
    return stdout;
  }
  if(ftruncate(fd, 0) != 0) {
    fclose(fp);
    return 0;
  }
  return fp;
}

static void
print_mapping(const Gate* gate, int literal, bool inputs_only)
{
  assert(literal != 0);
  for(const Handle* h = gate->handles; h; h = h->get_next())
    {
      if(h->get_type() != Handle::ht_NAME)
        continue;
      const NameHandle* name = static_cast<const NameHandle*>(h);
      if(inputs_only and !name->is_original_input())
        continue;
      DEBUG_ASSERT(name->get_name());
      fprintf(outfile, "c %s <-> %d\n", name->get_name(), literal);
    }
}

int
main(const int argc, const char** argv)
{
  BC *circuit = 0;
  int max_var_num;

  parse_options(argc, argv);
  verbstr = outfilename ? stdout : stderr;
  if(outfilename and (verbose or opt_print_input_gates)) {
    struct stat stream, target;
    /* On macOS /dev/stdout names a descriptor node, not the pipe or
     * regular file reported by fstat on the descriptor itself. */
    if(stat(outfilename, &target) == 0 and
       ((fstat(STDOUT_FILENO, &stream) == 0 and same_file(target, stream)) or
        (stat("/dev/stdout", &stream) == 0 and same_file(target, stream))))
      verbstr = stderr;
  }
  const char* const format = opt_output_xcnf ? "xcnf" : "cnf";
  
  verbose_print("Parsing from %s\n", infilename?infilename:"stdin");

  circuit = BC::parse_circuit(infile);
  if(circuit == 0)
    exit(1);

  if(outfilename) {
    outfile = open_output();
    if(!outfile) {
      fprintf(stderr, "cannot open `%s' for output\n", outfilename);
      delete circuit;
      return 1;
    }
  }
  if(infilename)
    fclose(infile);

  verbose_print("The circuit has %d gates\n", circuit->count_gates());


  if(opt_print_input_gates and verbstr)
    {
      /*
       * Print input gates
       */
      fprintf(verbstr, "The input gates are: ");
      circuit->print_input_gate_names(verbstr, " ");
      fprintf(verbstr, "\n");
    }
  
  /*
   * Mark values of assigned gates
   */
  while(!circuit->assigned_to_true.empty())
    {
      Gate *gate = circuit->assigned_to_true.front();
      circuit->assigned_to_true.pop_front();
      if(!circuit->force_true(gate))
	goto unsat_exit;
    }
  while(!circuit->assigned_to_false.empty())
    {
      Gate *gate = circuit->assigned_to_false.front();
      circuit->assigned_to_false.pop_front();
      if(!circuit->force_false(gate))
	goto unsat_exit;
    }

  /*
   * Remove all gate names beginning with the underscore character _
   */
  circuit->remove_underscore_names();

  /*
   * Set flags for simplifications
   */
  circuit->preserve_all_solutions = opt_preserve_all_solutions;

  /*
   * Simplify or at least share structure
   */
  if(opt_perform_simplifications)
    {
      if(!circuit->simplify(simplify_opts))
	goto unsat_exit;
    }
  else
    {
      if(!circuit->share())
	goto unsat_exit;
    }




  if(!circuit->cnf_normalize())
    goto unsat_exit;
  
  if(opt_perform_simplifications)
    {
      simplify_opts.preserve_cnf_normalized_form = true;
      if(!circuit->simplify(simplify_opts))
	goto unsat_exit;
    } 
  else
    {
      if(!circuit->share())
	goto unsat_exit;
    }
  
  

  /*
   * Print some statistics
   */
  if(verbose)
    {
      unsigned int max_min_height, max_max_height;
      circuit->compute_stats(max_min_height, max_max_height);
      verbose_print("The max-min height of the circuit is %u\n",
		    max_min_height);
      verbose_print("The max-max height of the circuit is %u\n",
		    max_max_height);
    }

  /*
   * Find the relevant gates and number them in temp field (aka COI)
   */
  {
    const bool keep_all = opt_preserve_all_solutions or !simplify_opts.use_coi;
    int nof_relevant_gates = 0;
    circuit->reset_temp_fields(-1);
    for(Gate* gate = circuit->first_gate; gate; gate = gate->next)
      {
	if(keep_all or (gate->determined and !gate->is_justified()))
	  gate->mark_coi(nof_relevant_gates);
      }

    /* sat_exit evaluates solved circuits directly. Otherwise the CNF must
     * retain the definitions that replaced original inputs. */
    if(nof_relevant_gates != 0 and (!keep_all or opt_cnf_polarity))
      {
        if(opt_cnf_polarity)
          circuit->mir_compute_polarity_information();

        for(BC::GateNameMap::iterator ni = circuit->named_gates.begin();
            ni != circuit->named_gates.end(); ni++)
          {
            const NameHandle* const name = (*ni).second;
            if(!name->is_original_input())
              continue;
            Gate* const gate = name->get_gate();
            gate->mark_coi(nof_relevant_gates);
            if(!opt_cnf_polarity or gate->determined)
              continue;

            /* A mapped definition must be exact for either input value. */
            gate->mir_propagate_polarity(true);
            gate->mir_propagate_polarity(false);
          }
      }

    verbose_print("The circuit has %d relevant gates\n", nof_relevant_gates);
    if(nof_relevant_gates == 0)
      {
	goto sat_exit;
      }
  }
  

  /*
   * Renumber the gates in temp-fields and
   * compute the number of relevant input gates
   */
  {
    int gate_num = 0;
    unsigned int nof_relevant_input_gates = 0;
    for(Gate* gate = circuit->first_gate; gate; gate = gate->next)
      {
        if(gate->temp == -1) {
          /* Not relevant */
          continue;
        }
        if(opt_cnf_notless and gate->type == Gate::tNOT) {
          /* NOT-less translation */
          assert(!gate->determined);
          assert(gate->children->child->type != Gate::tNOT);
          /* Keep relevant NOTs in the name table without a CNF variable. */
          gate->temp = 0;
        }
        else {
          gate->temp = ++gate_num;
        }
	if(gate->type == Gate::tVAR)
          nof_relevant_input_gates++;
      }
    max_var_num = gate_num;
    assert(max_var_num > 0);
    
    verbose_print("The circuit has %d relevant input gates\n",
		  nof_relevant_input_gates);
  }


  /*
   * Permute the CNF variable indices if required
   */
  if(opt_cnf_permute)
    {
      verbose_print("Permuting the CNF variables...");

      unsigned int* const perm = my_perm(max_var_num, opt_cnf_permute_seed);
      for(Gate* gate = circuit->first_gate; gate; gate = gate->next)
	{
	  assert(gate->temp <= max_var_num);
	  if(gate->temp <= 0)
	    continue;
	  gate->temp = perm[gate->temp];
	  assert(gate->temp > 0 && gate->temp <= max_var_num);
	}
      free(perm);
      verbose_print("done\n");
    }

  /*
   * Print info header
   */
  fprintf(outfile, "\
c This is a CNF SAT formula in the DIMACS CNF format,\n\
c produced with the bc2cnf translator by Tommi Junttila;\n\
c see http://users.ics.aalto.fi/tjunttil/circuits/index.html\n\
");
 
  /*
   * Print translation table
   */
  for(Gate* gate = circuit->first_gate; gate; gate = gate->next)
    {
      assert(gate->temp <= max_var_num);
      if(gate->temp == -1)
	continue;
      const int literal = (opt_cnf_notless && gate->type == Gate::tNOT)
        ? -gate->children->child->temp : gate->temp;
      assert(abs(literal) <= max_var_num);
      const bool inputs_only = opt_cnf_polarity and gate->type != Gate::tVAR;
      print_mapping(gate, literal, inputs_only);
    }


  {
    /*
     * Scan the CNF in order to find the number of clauses,
     * required by the DIMACS header
     */
    verbose_print("Computing cnf size...");

    unsigned int nof_cnf_clauses = 0;
    std::list<std::vector<int> *> cnf_clauses;
    std::list<std::vector<int> *> xor_clauses;
    for(Gate* gate = circuit->first_gate; gate; gate = gate->next)
      {
	DEBUG_ASSERT(gate->temp == -1 or
		     (gate->temp == 0 and opt_cnf_notless and
		      gate->type == Gate::tNOT) or
		     (0 < gate->temp and gate->temp <= max_var_num));
        if(gate->temp <= 0)
          continue;
        /*
         * Translation clauses
         */
	if(opt_output_xcnf) {
	  if(opt_cnf_polarity)
	    gate->xcnf_get_clauses_polarity(cnf_clauses, xor_clauses, opt_cnf_notless);
	  else
	    gate->xcnf_get_clauses(cnf_clauses, xor_clauses, opt_cnf_notless);
	} else {
	  if(opt_cnf_polarity)
	    gate->cnf_get_clauses_polarity(cnf_clauses, opt_cnf_notless);
	  else
	    gate->cnf_get_clauses(cnf_clauses, opt_cnf_notless);
	}

	nof_cnf_clauses += cnf_clauses.size();
	while(!cnf_clauses.empty()) {delete cnf_clauses.back(); cnf_clauses.pop_back(); }
	while(!xor_clauses.empty()) {delete xor_clauses.back(); xor_clauses.pop_back(); }

	/*
         * Unit clauses for constrained gates
         */
        if(gate->determined)
	  nof_cnf_clauses += 1;
	else
	  {
	    /* The following cases should really not happen... */
	    if(gate->type == Gate::tTRUE)
	      nof_cnf_clauses += 1;
	    else if(gate->type == Gate::tFALSE)
	      nof_cnf_clauses += 1;
	  }
      }

    verbose_print(" done\n");
    verbose_print("The cnf has %d variables and %d clauses\n",
		  max_var_num, nof_cnf_clauses);
    verbose_print("Printing the CNF formula...\n");

    /*
     * Print DIMACS header
     */
    fprintf(outfile, "p %s %d %u\n", format, max_var_num, nof_cnf_clauses);

    /*
     * Actually print the clauses
     */
    unsigned int nof_cnf_clauses_printed = 0;
    for(Gate *gate = circuit->first_gate; gate; gate = gate->next)
      {
        if(gate->temp <= 0)
          continue;
	assert(gate->temp > 0 && gate->temp <= max_var_num);
        /*
         * Get clauses
         */
	if(opt_output_xcnf) {
	  if(opt_cnf_polarity)
	    gate->xcnf_get_clauses_polarity(cnf_clauses, xor_clauses, opt_cnf_notless);
	  else
	    gate->xcnf_get_clauses(cnf_clauses, xor_clauses, opt_cnf_notless);
	} else {
	  if(opt_cnf_polarity)
	    gate->cnf_get_clauses_polarity(cnf_clauses, opt_cnf_notless);
	  else
	    gate->cnf_get_clauses(cnf_clauses, opt_cnf_notless);
	}

        while(!cnf_clauses.empty())
	  {
	    std::vector<int> *cl = cnf_clauses.back();
	    cnf_clauses.pop_back();
	    for(std::vector<int>::iterator li = cl->begin();
		li != cl->end();
		li++)
	      {
		const int lit = *li;
		assert(lit != 0 && abs(lit) <= max_var_num);
		fprintf(outfile, "%d ", lit);
	      }
	    fprintf(outfile, "0\n");
	    nof_cnf_clauses_printed++;
	    delete cl;
	  }
        while(!xor_clauses.empty())
	  {
	    std::vector<int> *cl = xor_clauses.back();
	    xor_clauses.pop_back();
	    fprintf(outfile, "x ");
	    for(std::vector<int>::iterator li = cl->begin();
		li != cl->end();
		li++)
	      {
		const int lit = *li;
		assert(lit != 0 && abs(lit) <= max_var_num);
		fprintf(outfile, "%d ", lit);
	      }
	    fprintf(outfile, "0\n");
	    delete cl;
	  }
	/*
         * Add unit clauses for constrained gates
         */
        if(gate->determined)
	  {
	    fprintf(outfile, "%s%d 0\n", gate->value?"":"-", gate->temp);
	    nof_cnf_clauses_printed++;
	  }
	else
	  {
	    /* The following cases should really not happen... */
	    if(gate->type == Gate::tTRUE)
	      {
		fprintf(outfile, "%d 0\n", gate->temp);
		nof_cnf_clauses_printed++;
	      }
	    else if(gate->type == Gate::tFALSE)
	      {
		fprintf(outfile, "-%d 0\n", gate->temp);
		nof_cnf_clauses_printed++;
	      }
	  }
      }
    assert(nof_cnf_clauses_printed == nof_cnf_clauses);

    verbose_print("Done\n");
  }
  
  goto done;

 sat_exit:
  verbose_print("The circuit was found satisfiable, constructing a truth assignment... ");

  /*
   * Assign irrelevant input gates to arbitrary values
   */
  for(Gate* gate = circuit->first_gate; gate; gate = gate->next)
    {
      if(gate->type == Gate::tVAR && !gate->determined)
	{
	  assert(gate->temp == -1);
	  gate->determined = true;
	  gate->value = false;
	}
    }

  /*
   * Evaluate rest of the irrelevant gates
   */
  for(Gate *gate = circuit->first_gate; gate; gate = gate->next)
    {
      if(!gate->determined)
	{
	  const bool evaluation_ok = gate->evaluate();
	  if(!evaluation_ok)
	    internal_error("%s:%u: Evaluation error",__FILE__,__LINE__);
	  DEBUG_ASSERT(gate->determined);
	}
    }

  /*
   * Check consistency
   */
  if(!circuit->check_consistency())
    {
      internal_error("%s:%u: Consistency check failed",__FILE__,__LINE__);
      exit(-1);
    }

  verbose_print(" done\n");
  verbose_print("Printing a dummy cnf containing the solution in comments\n");

  /* All values share one variable fixed true by the unit clause. */
  {
    const int true_literal = 1;
    fprintf(outfile, "c The instance was satisfiable\n");
    for(const Gate* gate = circuit->first_gate; gate; gate = gate->next)
      {
        assert(gate->determined);
        print_mapping(gate, gate->value ? true_literal : -true_literal, false);
      }
    fprintf(outfile, "p %s 1 1\n", format);
    fprintf(outfile, "%d 0\n", true_literal);
  }
  verbose_print("Done\n");

  goto done;

 unsat_exit:
  verbose_print("The circuit was found unsatisfiable, printing a dummy unsatisfiable cnf\n");

  /*
   * Print a small unsatisfiable CNF
   */
  fprintf(outfile, "c The instance was unsatisfiable\n");
  fprintf(outfile, "p %s 1 2\n", format);
  fprintf(outfile, "1 0\n");
  fprintf(outfile, "-1 0\n");

 done:
  delete circuit;
  const bool write_error = ferror(outfile);
  if(fclose(outfile) != 0 or write_error) {
    fprintf(stderr, "cannot write to `%s'\n",
            outfilename ? outfilename : "stdout");
    return 1;
  }
  return 0;
}
