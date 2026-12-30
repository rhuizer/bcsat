/*
 Copyright (C) 2002-2008 Tommi Junttila
 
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

#include <cerrno>
#include <climits>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "defs.hh"

const char *BCPACKAGE_VERSION = "version 0.40";

bool verbose = false;
FILE *verbstr = stderr;

void verbose_print(const char * fmt, ...)
{
  if(verbose && verbstr) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(verbstr, fmt, ap);
    va_end(ap);
    fflush(verbstr);
  }
}

void internal_error(const char * fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  fprintf(stderr,"Internal error: ");
  vfprintf(stderr, fmt, ap);
  fprintf(stderr, "\nAborting!\n");
  va_end(ap);
  exit(1);
}

static bool
same_file(const struct stat& a, const struct stat& b)
{
  return a.st_dev == b.st_dev and a.st_ino == b.st_ino;
}

FILE*
open_output(FILE* const infile, const char* const outfilename)
{
  /* Check the opened files before truncating, including hard links. */
  const int fd = outfilename ? open(outfilename, O_WRONLY | O_CREAT, 0666)
                             : STDOUT_FILENO;
  if(fd < 0)
    return 0;

  FILE* const fp = outfilename ? fdopen(fd, "w") : stdout;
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
  if(!outfilename)
    return stdout;
  /* Preserve the stream offset for descriptor paths, not for an ordinary
   * output file that happens to be open on stdout as well. */
  if(fd != STDOUT_FILENO and fstat(STDOUT_FILENO, &stream) == 0 and
     same_file(output, stream)) {
    struct stat target, device;
    if(strcmp(outfilename, "/dev/stdout") == 0 or
       strcmp(outfilename, "/dev/fd/1") == 0 or
       (stat(outfilename, &target) == 0 and !same_file(target, output) and
        stat("/dev/stdout", &device) == 0 and same_file(target, device))) {
      fclose(fp);
      return stdout;
    }
  }
  if(ftruncate(fd, 0) != 0) {
    fclose(fp);
    return 0;
  }
  return fp;
}

int
close_output(FILE* const outfile, const char* const outfilename)
{
  const bool write_error = ferror(outfile);
  if(fclose(outfile) != 0 or write_error) {
    fprintf(stderr, "cannot write to `%s'\n",
            outfilename ? outfilename : "stdout");
    return 1;
  }
  return 0;
}

/* Option errors can precede opening the first positional argument. */
bool stderr_aliases_input(int argc, const char** argv)
{
  struct stat input, stream;
  if(fstat(STDERR_FILENO, &stream) != 0 or !S_ISREG(stream.st_mode))
    return false;
  for(int i = 1; i < argc; ++i)
    if(argv[i][0] != '-')
      return stat(argv[i], &input) == 0 and same_file(input, stream);
  return fstat(STDIN_FILENO, &input) == 0 and same_file(input, stream);
}

FILE*
output_diagnostics(FILE* const infile, const char* const outfilename)
{
  /* Check the actual descriptor before any parser or output errors.
   * Those go to stderr even when verbose messages go to stdout.
   * A closed stderr slot can be reused by the read-only input itself. */
  struct stat input, stream, target, device;
  if(fstat(fileno(infile), &input) != 0 or
     (S_ISREG(input.st_mode) and fileno(infile) != STDERR_FILENO and
      fstat(STDERR_FILENO, &stream) == 0 and same_file(input, stream)))
    return 0;

  /* Logging starts before the parser reads the input. */
  if(outfilename and fstat(STDOUT_FILENO, &stream) == 0 and
     !(S_ISREG(input.st_mode) and same_file(input, stream))) {
    /* On macOS /dev/stdout can name a descriptor node rather than
     * the pipe or regular file reported by fstat. */
    const bool to_stdout = stat(outfilename, &target) == 0 and
      (same_file(target, stream) or
       (stat("/dev/stdout", &device) == 0 and same_file(target, device)));
    if(!to_stdout)
      return stdout;
  }

  return stderr;
}

bool parse_unsigned(const char* text, unsigned int& value)
{
  if(*text < '0' or *text > '9')
    return false;

  char* end;
  errno = 0;
  const unsigned long n = strtoul(text, &end, 10);
  if(errno == ERANGE or n > UINT_MAX or *end != '\0')
    return false;

  value = static_cast<unsigned int>(n);
  return true;
}

unsigned int my_log2(unsigned int n)
{
  unsigned int result = 0;
  while(n > 0)
    {
      result++;
      n = n / 2;
    }
  return result;
}



/*
 * Generate a permutation of {1,...,n}
 */
unsigned int *my_perm(const unsigned int n, const unsigned int seed)
{
  unsigned int *perm = (unsigned int *)malloc((n + 1) * sizeof(unsigned int));

  for(unsigned int i = 0; i <= n; i++)
    perm[i] = i;

  srand(seed);

  for(unsigned int i = 1; i < n; i++)
    {
      const int j = (rand() % (n - i + 1)) + i;
      const unsigned int temp = perm[j];
      perm[j] = perm[i];
      perm[i] = temp;
    }

  return perm;
}



/*
 *
 */
unsigned int count_ones(unsigned int v)
{
  static const unsigned int sub[16] = {0,1,1,2,
				       1,2,2,3,
				       1,2,2,3,
				       2,3,3,4};
  unsigned int result = 0;
  while(v > 0)
    {
      result += sub[v & 0x0f];
      v = v >> 4;
    }
  return result;
}
