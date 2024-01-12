#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>
#include <stdbool.h>
#include <errno.h>
#include <getopt.h>

#include "lzw.h"

static const char *infile = NULL;
static const char *outfile = NULL;
static bool compress = false;
static size_t maxlen = 0;

bool verbose = false;
bool gentrace = false;
bool gentraindata = false;

static void print_version(void) {
	printf("%s\n", LZW_EDDY_VERSION);
}

static void print_banner(void) {
	printf("lzw-compress: ");
	print_version();
}

static void
print_usage(void)
{
  fprintf(stderr, "USAGE: lzw-compress -c file|-d file -o outfile [-m maxlen] [--verbose] [--version]\n");
}

static bool
parse_args(int argc, char **argv)
{
  // Define long options
  static struct option long_options[] = {
    {"compress", required_argument, 0, 'c'},
    {"decompress", required_argument, 0, 'd'},
    {"extract", required_argument, 0, 'd'},
    {"output", required_argument, 0, 'o'},
    {"maxlen", required_argument, 0, 'm'},
    {"verbose", no_argument, 0, 'v'},
    {"version", no_argument, 0, 'V'},
    {"gentrace", no_argument, 0, 'g'},
	{"gentraindata", no_argument, 0, 't'},
    {0, 0, 0, 0} // Terminating entry
    };
  int option;
  int optionIndex = 0;


  // Parse command-line options using getopt_long
  while ((option = getopt_long(argc, argv, "c:d:o:m:vV:t", long_options, &optionIndex)) != -1)
  {
    switch (option)
    {
    case 'c':
      compress = true;
      infile = optarg;
      break;

    case 'd':
      compress = false;
      infile = optarg;
      break;

    case 'o':
      outfile = optarg;
      break;

    case 'm':
		  maxlen = atoi(optarg);
		  break;

    case 'v':
      verbose = true;
      break;

    case 'g':
      gentrace = true;
      break;
	case 't':
		gentraindata=true;
		break;

    case 'V':
      print_version();
      exit(0);


    case '?':
      // Error handling for unknown options
      return false;

    default:
      // Error handling for unexpected cases
      return false;
    }
  }

  if (optind != argc)
  {
    fprintf(stderr, "ERROR: unexpected tail operands on command line.\n");
    return false;
  }
  return true;
}

static void lzw_compress_file(const char *srcfile, const char *destfile) {
	FILE *ifile = fopen(srcfile, "rb");

	if (!ifile) {
		fprintf(stderr, "Error: %m\n");
		return;
	}
	fseek(ifile, 0, SEEK_END);
	long slen = ftell(ifile);
	fseek(ifile, 0, SEEK_SET);

	if (verbose)
    printf("Compressing %zu bytes.\n", (size_t)slen);
	FILE *ofile = fopen(destfile, "wb");
	if (ofile) {
		uint8_t *src = (uint8_t *)malloc(slen);
		if (!src) {
			fprintf(stderr, "ERROR: memory allocation of %ld bytes failed.\n", slen);
			exit(1);
		}
		uint8_t dest[4096];
//-c /home/donayam/Documents/lzw-compress/tests/AaAx64.txt -o /home/donayam/Documents/lzw-compress/FOO.txt.lzw
		struct lzw_state state;
		if (maxlen > 0) {
			state.longest_prefix_allowed = maxlen;
			printf("WARNING: Restricting maximum prefix length to %zu.\n", state.longest_prefix_allowed);
		}

		if ((fread(src, slen, 1, ifile) != 1) && (ferror(ifile) != 0)) {
			fprintf(stderr, "fread '%s': %s", srcfile, strerror((enum lzw_errors)errno));
			exit(EXIT_FAILURE);
		}

		ssize_t res, written = 0;
		while ((res = lzw_compress(&state, src, slen, dest, sizeof(dest))) > 0) {
			fwrite(dest, res, 1, ofile);
			written += res;
		}
		printf("\n%zd bytes written to output",written);
		if (res == 0)
    	{
     		if (verbose)
			  printf("%zd bytes written to output, reduction=%2.02f%% (longest prefix=%zu).\n",
					     written, (1.0f - ((float)written/slen)) * 100.0f, state.longest_prefix);
		} else if (res < 0) {
			fprintf(stderr, "Compression returned error: %s (err: %zd)\n", lzw_strerror((enum lzw_errors)res), res);
		}
		fclose(ofile);
		free(src);
	} else {
		fprintf(stderr, "Error: %m\n");
	}
	fclose(ifile);
}

static void lzw_decompress_file(const char *srcfile, const char *destfile) {
	FILE *ifile = fopen(srcfile, "rb");

	if (!ifile) {
		fprintf(stderr, "Error: %m\n");
		return;
	}
	fseek(ifile, 0, SEEK_END);
	long slen = ftell(ifile);
	fseek(ifile, 0, SEEK_SET);

	if (slen > 0) {
		if (verbose)
      printf("Decompressing %zu bytes.\n", (size_t)slen);
		FILE *ofile = stdout;
		if (strcmp(destfile, "-") != 0) {
			ofile = fopen(destfile, "wb");
		}
		if (ofile) {
			uint8_t dest[4096];
			size_t dest_len = sizeof(dest);
			if (maxlen > 0 && maxlen + 1 < dest_len) {
				dest_len = maxlen + 1;
				printf("WARNING: Restricting output buffer to %zu bytes.\n", dest_len);
			}
			uint8_t *src = (uint8_t *)malloc(slen);
			if (!src) {
				fprintf(stderr, "ERROR: memory allocation of %ld bytes failed.\n", slen);
				exit(1);
			}

			if ((fread(src, slen, 1, ifile) != 1) && (ferror(ifile) != 0)) {
				fprintf(stderr, "fread '%s': %s", srcfile, strerror((enum lzw_errors)errno));
				exit(EXIT_FAILURE);
			}

			struct lzw_state state;

			ssize_t res, written = 0;
			// Returns 0 when done, otherwise number of bytes written to destination buffer. On error, < 0.
			while ((res = lzw_decompress(&state, src, slen, dest, dest_len)) > 0) {
				fwrite(dest, res, 1, ofile);
				written += res;
			}
			if (res == 0)
      {
        if (verbose)
				  printf("%zd bytes written to output, expansion=%2.2f%% (longest prefix=%zu).\n",
                 written, ((float)written/slen - 1.0f) * 100.0f, state.longest_prefix);
			} else if (res < 0) {
				fprintf(stderr, "Decompression returned error: %s (err: %zd)\n", lzw_strerror((enum lzw_errors)res), res);
			}
			fclose(ofile);
			free(src);
		} else {
			fprintf(stderr, "Error: %m\n");
		}
	}
	fclose(ifile);
}

int main(int argc, char *argv []) {
	if (!parse_args(argc, argv))
  {
    print_usage();
    return 1;
  }

  if (verbose)
  {
	  print_banner();
	  printf("Compiled Configuration: LZW_MIN_CODE_WIDTH=%d, LZW_MAX_CODE_WIDTH=%d, LZW_MAX_CODES=%lu, sizeof(lzw_state)=%zu\n",
           LZW_MIN_CODE_WIDTH, LZW_MAX_CODE_WIDTH, LZW_MAX_CODES, sizeof(struct lzw_state));
  }

	if (!infile)
  {
    fprintf(stderr, "ERROR: no input file specified.\n");
    print_usage();
		return 1;
	}
	if (!outfile)
  {
    fprintf(stderr, "ERROR: no output file specified.\n");
    print_usage();
		return 1;
	}

	if (compress) {
		lzw_compress_file(infile, outfile);
	} else {
		lzw_decompress_file(infile, outfile);
	}

	return 0;
}
