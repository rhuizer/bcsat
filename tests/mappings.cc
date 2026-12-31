#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

struct Formula {
  int variables = -1;
  map<string, int> names;
  vector<vector<int>> clauses;
  vector<vector<int>> xor_clauses;
};

static int number(const string& token)
{
  istringstream in(token);
  int value;
  if(!(in >> value) or !in.eof())
    throw runtime_error("Invalid integer: " + token);
  return value;
}

// BC keeps the quotes as part of the identifier and treats backslashes
// literally. A quoted name can even contain the mapping separator.
static bool read_name(istream& in, string& name)
{
  in >> ws;
  if(in.peek() != '"')
    return bool(in >> name);
  in.get();
  if(!getline(in, name, '"') or in.eof() or name.empty() or
     (in.peek() != EOF and !isspace(in.peek())))
    throw runtime_error("Malformed quoted name");
  name = '"' + name + '"';
  return true;
}

static Formula read_cnf(istream& input, const string& format)
{
  Formula cnf;
  int count = -1;
  bool is_xor = false;
  vector<int> clause;
  string line;
  while(getline(input, line)) {
    istringstream fields(line);
    string token;
    if(!(fields >> token))
      continue;
    if(token == "c") {
      string name, arrow, literal, extra;
      if(!read_name(fields, name) or !(fields >> arrow) or arrow != "<->")
        continue;
      if(!(fields >> literal) or fields >> extra)
        throw runtime_error("Malformed mapping: " + line);
      if(!cnf.names.emplace(name, number(literal)).second)
        throw runtime_error("Duplicate mapping for " + name);
      continue;
    }
    if(token == "p") {
      string kind, vars, clauses, extra;
      if(cnf.variables != -1 or !(fields >> kind >> vars >> clauses) or
         kind != format or fields >> extra)
        throw runtime_error("Invalid DIMACS header: " + line);
      cnf.variables = number(vars);
      count = number(clauses);
      if(cnf.variables < 0 or count < 0)
        throw runtime_error("Negative DIMACS count");
      if(cnf.variables > 16)
        throw runtime_error("Exhaustive check limited to 16 CNF variables");
      continue;
    }
    if(cnf.variables < 0)
      throw runtime_error("Clause before DIMACS header");
    if(token == "x") {
      if(format != "xcnf" or !clause.empty() or !(fields >> token))
        throw runtime_error("Unexpected XOR clause: " + line);
      is_xor = true;
    }
    do {
      const int literal = number(token);
      if(literal < -cnf.variables or literal > cnf.variables)
        throw runtime_error("Literal out of range: " + token);
      if(literal)
        clause.push_back(literal);
      else {
        (is_xor ? cnf.xor_clauses : cnf.clauses).push_back(clause);
        clause.clear();
        is_xor = false;
      }
    } while(fields >> token);
  }
  // bc2cnf counts only ordinary clauses in the XCNF header.
  if(input.bad() or !input.eof() or cnf.variables < 0 or !clause.empty() or
     cnf.clauses.size() != static_cast<size_t>(count))
    throw runtime_error("Incomplete CNF or incorrect clause count");
  if(format == "xcnf" and cnf.xor_clauses.empty())
    throw runtime_error("XCNF fixture did not exercise an XOR clause");
  for(const auto& entry : cnf.names) {
    const int literal = entry.second;
    if(!literal or literal < -cnf.variables or literal > cnf.variables)
      throw runtime_error("Invalid mapping for " + entry.first);
  }
  return cnf;
}

static void check(const Formula& cnf, const string& inputs,
                  const set<string>& expected, bool all)
{
  vector<int> projection;
  // Preprocessing can prove UNSAT before any variables are numbered.
  if(!expected.empty()) {
    istringstream names(inputs);
    string name;
    while(read_name(names, name)) {
      auto it = cnf.names.find(name);
      if(it == cnf.names.end())
        throw runtime_error("Missing mapping for " + name);
      projection.push_back(it->second);
    }
  }
  for(const string& row : expected)
    if(row.size() != projection.size() or
       row.find_first_not_of("01") != string::npos)
      throw runtime_error("Invalid expected row: " + row);

  auto describe = [&](const string& row) {
    ostringstream message;
    message << inputs << ": " << row << " (mapped literals:";
    for(int literal : projection)
      message << ' ' << literal;
    return message.str() + ")";
  };

  set<string> found;
  for(unsigned bits = 0; bits < (1u << cnf.variables); ++bits) {
    auto value = [bits](int literal) {
      const bool bit = (bits >> (abs(literal) - 1)) & 1u;
      return literal > 0 ? bit : !bit;
    };
    auto satisfied = [&](const vector<int>& clause) {
      return any_of(clause.begin(), clause.end(), value);
    };
    auto odd = [&](const vector<int>& clause) {
      return count_if(clause.begin(), clause.end(), value) % 2 == 1;
    };
    if(!all_of(cnf.clauses.begin(), cnf.clauses.end(), satisfied) or
       !all_of(cnf.xor_clauses.begin(), cnf.xor_clauses.end(), odd))
      continue;
    if(expected.empty())
      throw runtime_error("Expected UNSAT but found a satisfying assignment");
    string row;
    for(int literal : projection)
      row += value(literal) ? '1' : '0';
    if(!expected.count(row))
      throw runtime_error("Unexpected assignment for " + describe(row));
    found.insert(row);
  }
  if(!expected.empty() and found.empty())
    throw runtime_error("Expected SAT but no assignment satisfies the CNF");
  if(all)
    for(const string& row : expected)
      if(!found.count(row))
        throw runtime_error("Missing assignment for " + describe(row));
}

int main(int argc, char** argv)
{
  try {
    if(argc < 4 or
       (string(argv[1]) != "default" and string(argv[1]) != "all") or
       (string(argv[2]) != "cnf" and string(argv[2]) != "xcnf"))
      throw runtime_error("Expected mode, format, inputs and truth table rows");
    const Formula cnf = read_cnf(cin, argv[2]);
    const set<string> expected(argv + 4, argv + argc);
    check(cnf, argv[3], expected, string(argv[1]) == "all");
    return 0;
  } catch(const exception& error) {
    cerr << error.what() << '\n';
    return 1;
  }
}
