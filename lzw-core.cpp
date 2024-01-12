/*
	Variable-length code LZW compressor and decompressor for fixed-memory decoding.
	Copyright (c) 2020-2022, Eddy L O Jansson. Licensed under The MIT License.

	See https://github.com/eloj/lzw-eddy
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>
#include <stdbool.h>
#include <ctype.h>

#include "lzw.h"

#define SYMBOL_BITS 8
#define SYMBOL_MASK ((1UL << SYMBOL_BITS)-1)
#define PARENT_BITS LZW_MAX_CODE_WIDTH
#define PARENT_SHIFT SYMBOL_BITS
#define PARENT_MASK ((1UL << PARENT_BITS)-1)
#define PREFIXLEN_BITS LZW_MAX_CODE_WIDTH
#define PREFIXLEN_SHIFT (PARENT_BITS+SYMBOL_BITS)
#define PREFIXLEN_MASK ((1UL << PREFIXLEN_BITS)-1)
/*
What it is really is the "root size". The actual size, in bits, of the compression codes
actually changes during compression/decompression, and I will refer to that size here as 
the "compression size". The initial table is just the codes for all the roots, as usual, 
but two special codes are added on top of those. The "code size" N is set to max(2,bits-per-pixel). 
In the table the roots take up slots #0 through #(2**N-1), and the special codes are (2**N) and (2**N + 1). 
*/
#define CODE_CLEAR (1UL << SYMBOL_BITS) //256, As for the special codes: <CC> or the clear code, is (2**N)
#define CODE_EOF (CODE_CLEAR+1) //257, <EOI>, or end-of-information, is (2**N + 1).
#define CODE_FIRST (CODE_CLEAR+2)

static_assert((LZW_MAX_CODE_WIDTH >= LZW_MIN_CODE_WIDTH), "");
static_assert(SYMBOL_BITS <= sizeof(sym_t)*8, "sym_t type too small");
static_assert((SYMBOL_BITS + PARENT_BITS + PREFIXLEN_BITS) <= sizeof(lzw_node)*8, "lzw_node type too small");
static_assert((LZW_MAX_CODE_WIDTH*2 - 1) < sizeof(bitres_t)*8, "bitres_t type too small");

static inline sym_t lzw_node_symbol(lzw_node node) {
	return node & SYMBOL_MASK;
}

static inline code_t lzw_node_parent(lzw_node node) {
	return (node >> PARENT_SHIFT) & PARENT_MASK;
}

static inline code_t lzw_node_prefix_len(lzw_node node) {
	return (node >> PREFIXLEN_SHIFT) & PREFIXLEN_MASK;
}

static inline lzw_node lzw_make_node(sym_t symbol, code_t parent, code_t len) {
	lzw_node node = (len << PREFIXLEN_SHIFT) | (parent << PARENT_SHIFT) | symbol;
	return node;
}

static inline uint32_t mask_from_width(uint32_t width) {
	return (1UL << width)-1;
}

static void lzw_reset(struct lzw_state *state) {
	state->tree.prev_code = CODE_EOF;
	state->tree.next_code = CODE_FIRST;
	state->tree.code_width = LZW_MIN_CODE_WIDTH;
	state->must_reset = false;
}

static void lzw_init(struct lzw_state *state) {
	for (size_t i=0 ; i < (1UL << SYMBOL_BITS) ; ++i) {
		state->tree.node[i] = lzw_make_node((sym_t)i, 0, 0);
	}
	state->rptr = 0;
	state->bitres = 0;
	state->bitres_len = 0;
	state->was_init = true;
	lzw_reset(state);
}

const char *lzw_strerror(enum lzw_errors errnum) {
	const char *errstr = "Unknown error";

	switch (errnum) {
		case LZW_NOERROR:
			errstr = "No error";
			break;
		case LZW_DESTINATION_TOO_SMALL:
			errstr = "Destination buffer too small";
			break;
		case LZW_INVALID_CODE_STREAM:
			errstr = "Invalid code stream";
			break;
		case LZW_STRING_TABLE_FULL:
			errstr = "String table full";
			break;

	}
	return errstr;
}

char
lzw_node_type(struct lzw_state *state, code_t code)
{
  if (code < CODE_CLEAR)
    return 'c';
  else if (code == CODE_CLEAR)
    return 's';
  else if (code == CODE_EOF)
    return 's';
  else
    return '#';
}

void lzw_print_state(struct lzw_state *state){
	printf("bitres = %ld\n",state->bitres);
	printf("bitres_len = %ld\n",state->bitres_len);
	printf("longest_prefix = %ld\n",state->longest_prefix);
	printf("longest_prefix_allowed = %ld\n",state->longest_prefix_allowed);
	printf("state->tree.code_width = %ld\n",state->tree.code_width);
	printf("state->tree.prev_code = %ld\n",state->tree.prev_code);
	printf("state->tree.next_code = %ld\n",state->tree.next_code);

}
void
lzw_print_node(struct lzw_state *state, code_t code)
{
  lzw_node node = state->tree.node[code];
  lzw_node parent = lzw_node_parent(node);
  if (parent != 0)
    lzw_print_node(state, parent);

  unsigned char c = (char)lzw_node_symbol(node);
  switch (c)
  {
  case '\n':
    printf("\\n");
    break;

  case '\r':
    printf("\\r");
    break;

  case '\t':
    printf("\\t");
    break;

  default:
    if (isprint(c))
      printf("%c", c);
    else
      printf("\\x%02x", (unsigned int)c);
  }
}

void
lzw_print_table(struct lzw_state *state)
{
  printf("TABLE start\n");
  for (code_t code=0; code < (1UL << state->tree.code_width); code++)
  {
    if (code == CODE_CLEAR)
      printf("[%5d] type: %c, len: %2d, string: CODE_CLEAR\n", code, lzw_node_type(state, code), 1);
    else if (code == CODE_EOF)
      printf("[%5d] type: %c, len: %2d, string: CODE_EOF\n", code, lzw_node_type(state, code), 1);
    else
    {
      printf("[%5d] type: %c, len: %2d, string: `", code, lzw_node_type(state, code), lzw_node_prefix_len(state->tree.node[code])+1);
      lzw_print_node(state, code); printf("'\n");
    }
  }
  printf("TABLE end\n");
}


ssize_t lzw_decompress(struct lzw_state *state, uint8_t *src, size_t slen, uint8_t *dest, size_t dlen) {
	if (state->was_init == false)
		lzw_init(state);

	// Keep local copies so that we can exit and continue without losing bits.
	uint32_t bitres = state->bitres;
	uint32_t bitres_len = state->bitres_len;

	uint32_t code = 0;
	size_t wptr = 0;

	while (state->rptr < slen) {
		// Fill bit-reservoir.
		while ((bitres_len < state->tree.code_width) && (state->rptr < slen)) {
			bitres |= src[state->rptr++] << bitres_len;
			bitres_len += 8;
		}

		state->bitres = bitres;
		state->bitres_len = bitres_len;

		if (state->bitres_len < state->tree.code_width) {
			return LZW_INVALID_CODE_STREAM;
		}

		code = bitres & mask_from_width(state->tree.code_width);
		bitres >>= state->tree.code_width;
		bitres_len -= state->tree.code_width;

		if (code == CODE_CLEAR) {
			if (state->tree.next_code != CODE_FIRST)
				lzw_reset(state);
			continue;
		} else if (code == CODE_EOF) {
			break;
		} else if (state->must_reset) {
			// ERROR: Ran out of space in string table
			return LZW_STRING_TABLE_FULL;
		}

		if (code <= state->tree.next_code) {
			bool known_code = code < state->tree.next_code;
			code_t tcode = known_code ? code : state->tree.prev_code;
			size_t prefix_len = 1 + lzw_node_prefix_len(state->tree.node[tcode]);
			uint8_t symbol = 0;

			assert(prefix_len > 0);

			// Invalid state, invalid input.
			if (!known_code && state->tree.prev_code == CODE_EOF) {
				return LZW_INVALID_CODE_STREAM;
			}

			// Track longest prefix seen.
			if (prefix_len > state->longest_prefix) {
				state->longest_prefix = prefix_len;
			}

			// Check if prefix alone too large for output buffer. User could start over with a larger buffer.
			if (prefix_len + (known_code ? 0 : 1) > dlen) {
				return LZW_DESTINATION_TOO_SMALL;
			}

			// Check if room in output buffer, else return early.
			if (wptr + prefix_len + (known_code ? 0 : 1) > dlen) {
				return wptr;
			}

			// Write out prefix to destination
			for (size_t i=0 ; i < prefix_len ; ++i) {
				symbol = lzw_node_symbol(state->tree.node[tcode]);
				dest[wptr + prefix_len - 1 - i] = symbol;
				tcode = lzw_node_parent(state->tree.node[tcode]);
			}
			wptr += prefix_len;

			// Add the first character of the prefix as a new code with prev_code as the parent.
			if (state->tree.prev_code != CODE_EOF) {
				if (!known_code) {
					assert(code == state->tree.next_code);
					assert(wptr < dlen);
					dest[wptr++] = symbol; // Special case for new codes.
				}

				state->tree.node[state->tree.next_code] = lzw_make_node(symbol, state->tree.prev_code, 1 + lzw_node_prefix_len(state->tree.node[state->tree.prev_code]));

				// TODO: Change to ==
				if (state->tree.next_code >= mask_from_width(state->tree.code_width)) {
					if (state->tree.code_width == LZW_MAX_CODE_WIDTH) {
						// Out of bits in code, next code MUST be a reset!
						state->must_reset = true;
						state->tree.prev_code = code;
						continue;
					}
					++state->tree.code_width;
				}
				state->tree.next_code++;
			}
			state->tree.prev_code = code;
		} else {
			// Desynchronized, probably corrupt/invalid input.
			return LZW_INVALID_CODE_STREAM;
		}
	}
	return wptr;
}
/*
The function searchs if prefix of length=len exists in the table.
if  len == 1  
	then it the prefix is one of the roots(the first 256 chars). So just return it. 
else
	start from the current code and compare it with all the codes untill the CODE_FIRST (258)()
*/
static bool
lzw_string_table_lookup(struct lzw_state *state, uint8_t *prefix, size_t len, code_t *code)
{
    bool found = false;
	assert (len > 0);
	if(gentraindata){
		printf("\nLook up,Prefix is %ld\n",len);
		for(int m=0;m<len;m++){
		    uint8_t x = prefix[m];
			char c = (char)x;
			printf("%c",c);
		}
		printf("\n");
	}

	if (len == 1) {
		if(gentraindata){
			printf("!%d,",prefix[0]);
		}
		*code = state->tree.node[prefix[0]];
		
		return true;
	}

	// PERF: This is slow, we should store an array of hashes to use as an initial comparison before walking the tree.
	// NOTE: It's imperative that we search newest to oldest. When limiting the prefix length, we'll
	// end up with duplicate prefixes, and only the newest code is valid for the decoder to stay in sync.
	for (size_t i=state->tree.next_code - 1 ; i >= CODE_FIRST ; --i) // start from the lattest code and search up to CODE_FIRST
  	{
		assert(i < LZW_MAX_CODES);
		if(gentraindata){
			printf("->%ld,",i);
		}
		lzw_node node = state->tree.node[i];

		if (len - 1 == lzw_node_prefix_len(node)) //If the prefix length does not much then the string won't match 
    	{
			// compare each character, Since our storage contains (parent code | symbol) after comparing 
			// the current symbol we need to go to the parent node to get the next symbol until we reach at one of the root symbols 
			// this loop can be avoided if we store all the prefix symbols(or hash of the symbols) in the table. 
			// We will be trading memroy for perforamnce,
			// 
			for (size_t j=0 ; j < len ; ++j) 
			{
				if (prefix[len-j-1] != lzw_node_symbol(node)) // if any of the symbols don't match brake 
					break;
				if (lzw_node_prefix_len(node) == 0) // check if we have reached at the root node  
				{
						*code = (code_t)i;
						//at this point we should have compared all our prefix otherwise something is wrong in the implementation 
						//so throw an exception. This is because we are comparing for lattest to the oldest code and if we find a full match 
						//then since this will be the best compression we will be using it
						assert(j == len - 1); 
						found = true;
					break;
				}
				if(gentraindata){
					printf("/%d,",lzw_node_parent(node));
				}
				node = state->tree.node[lzw_node_parent(node)]; // find the parent node to find the next symbol in the prefix 
			}
			if (found)
       			break;
		}
	}

	return found;
}

static
void lzw_output_code(struct lzw_state *state, code_t code)
{
	assert(state->bitres_len + state->tree.code_width <= sizeof(bitres_t)*8); // maybe increase size of bitres_t?
	printf("\nbitres=%d, bitres_len=%d, code width=%d,code=%d\n",state->bitres,state->bitres_len,state->tree.code_width,code);
	state->bitres |= code << state->bitres_len;
	state->bitres_len += state->tree.code_width;
	state->tree.prev_code = code;
	printf("bitres=%d, bitres_len=%d, code width=%d\n",state->bitres,state->bitres_len,state->tree.code_width);
  if (gentrace)
  {
    switch (code)
    {
    case CODE_CLEAR:
      printf("EMIT   type: %c, code: %5d, len: %2d, string: CODE_CLEAR\n", lzw_node_type(state, code), code, 1);
      break;

    case CODE_EOF:
      printf("EMIT   type: %c, code: %5d, len: %2d, string: CODE_EOF\n", lzw_node_type(state, code), code, 1);
      break;

    default:
      printf("EMIT   type: %c, code: %5d, len: %2d, string: `", lzw_node_type(state, code), code, lzw_node_prefix_len(state->tree.node[code])+1); lzw_print_node(state, code); printf("'\n");
    }
  }
	// printf("<CODE:%d width=%d reservoir:%02d/%zu:%02x>\n", code, state->tree.code_width, state->bitres_len, sizeof(bitres_t)*8, state->bitres);
}

static void lzw_flush_reservoir(struct lzw_state *state, uint8_t *dest, bool final) {
	// SECURITY: We assume we have enough space left in dest!

	// Write codes to output.
	while (state->bitres_len >= 8) {
		dest[state->wptr++] = state->bitres & 0xFF;
		state->bitres >>= 8;
		state->bitres_len -= 8;
		// printf("DEBUG: Flushed: %02x, reservoir:%02d/%zu:%02x\n", dest[state->wptr-1], state->bitres_len, sizeof(bitres_t)*8, state->bitres);
	}

	if (final && state->bitres_len > 0) {
		// printf("DEBUG: Flushing last %d bits.\n", state->bitres_len);
		dest[state->wptr++] = state->bitres;
		state->bitres = 0;
		state->bitres_len = 0;
		// printf("DEBUG: Flushed: %02x, reservoir:%02d/%zu:%02x\n", dest[state->wptr-1], state->bitres_len, sizeof(bitres_t)*8, state->bitres);
	}
}

ssize_t
lzw_compress(struct lzw_state *state, uint8_t *src, size_t slen, uint8_t *dest, size_t dlen)
{
	// lzw_print_state(state);
	printf("\nWASRESET...%ld\n",CODE_CLEAR);
	if (state->was_init == false)
    {
		lzw_init(state);
		lzw_output_code(state, CODE_CLEAR);
	}

	code_t code = CODE_EOF;
	size_t prefix_end = 0;
	state->wptr = 0;
	// lzw_print_state(state);
	// return 0; 
	
	bool new_string=1;
	
	while (state->rptr + prefix_end < slen)
  	{
		
		// Ensure we have enough space for flushing codes.
		if (state->wptr + (state->tree.code_width >> 3) + 1 + 2 + 2 > dlen) // Also reserve bits for worst-case 16-bit CLEAR + EOF code
    	{
			return state->wptr;
		}

		++prefix_end;

		if(gentraindata ){
			if(new_string==1){
				printf("\n%s","<s>");
				new_string = 0;
				// uint8_t *x = src + state->rptr + prefix_end;
				// char c = (char)*x;
				// printf("\n%c",c);
			}
		}
		
		
		// lookup prefix in string table
		bool overlong = ((state->longest_prefix_allowed > 0) && (prefix_end >= state->longest_prefix_allowed));
		bool existing_code = lzw_string_table_lookup(state, src + state->rptr, prefix_end, &code);
		if (!existing_code || overlong)
		{		
			
				new_string = 1;
			
				assert(code != CODE_CLEAR);
				assert(code != CODE_EOF);

				uint8_t symbol = src[state->rptr + prefix_end - 1];
				code_t parent = code;
				if(gentraindata){
					printf("~%d,",parent);
				}
				code_t parent_len = 1 + lzw_node_prefix_len(state->tree.node[parent]);

				// Output code _before_ we potentially change the bit-width.
				lzw_output_code(state, parent);
				printf("outputed %ld",parent);
				// Handle code width expansion.
				if (state->tree.next_code == (1UL << state->tree.code_width)
				#if LZW_MAX_CODE_WIDTH == 16
								|| (state->tree.next_code == LZW_MAX_CODES - 1) /* special case for wrapping on 16-bit code_t */
				#endif
				)
				{ 
					if (state->tree.code_width < LZW_MAX_CODE_WIDTH) {
						if (gentrace)
						printf("DEBUG: Expanding bitwidth to %d\n", state->tree.code_width + 1);
						++state->tree.code_width;
						
					} else {
						printf("about to rest %ld, width=%d",code,state->tree.next_code);
						// if (gentrace)
						//  printf("DEBUG: Max code-width reached -- Issuing clear/reset\n");
						lzw_flush_reservoir(state, dest, false);
						lzw_output_code(state, CODE_CLEAR);
						if (gentrace)
							lzw_print_table(state);
						lzw_reset(state);
						lzw_flush_reservoir(state, dest, false);
						state->tree.next_code = CODE_EOF; // XXX: Required for compatibility with puzznic.
					}
				}
				assert(state->tree.next_code < LZW_MAX_CODES);
				if(gentraindata){
					printf("#%d,",state->tree.next_code+1);
				}
				state->tree.node[state->tree.next_code++] = lzw_make_node(symbol, parent, parent_len);

				if (parent_len > state->longest_prefix) {
					state->longest_prefix = parent_len;
				}

				state->rptr += parent_len;
				prefix_end = 0;

				lzw_flush_reservoir(state, dest, false);

				if (gentrace)
				{
					code_t code = state->tree.next_code-1;
					printf("INSERT type: I, code: %5d, len: %2d, string: `", code, lzw_node_prefix_len(state->tree.node[code])+1); lzw_print_node(state, code); printf("'\n");
					// printf("INSERT @ %5d string: ", state->tree.next_code-1); lzw_print_node(state, state->tree.next_code-1); printf("\n");
					// printf("New prefix from src[%zu], adding symbol '%c' (%02x) as code %d w/ parent %d parent len %d\n",
					//        state->rptr + prefix_end, symbol, symbol, state->tree.next_code-1, parent, parent_len);
					// lzw_print_node(state, state->tree.next_code-1); printf("\n");
				}
		}
	}
	printf("Prefix end = %ld",prefix_end);
	if (prefix_end != 0) {
		printf("Last code = %d",code);
		// printf("DEBUG: Last prefix existed, writing existing code %d to stream\n", code);
		lzw_output_code(state, code);
		lzw_flush_reservoir(state, dest, false);
		state->rptr += prefix_end;
		prefix_end = 0;
	}

	// WARN: Problem with this is that we can't chain encodes, add 'final' flag to compression call?
	// NIGHTMARE: Handle zero-input
	if ((state->rptr + prefix_end == slen && state->tree.prev_code != CODE_EOF)
		// This happens to be true if we're called with slen=0, but only the first time as we now flush the bits.
		|| (state->wptr == 0 && state->bitres_len > 0)) {
		printf("Special last Code");
		lzw_output_code(state, CODE_EOF);
		lzw_flush_reservoir(state, dest, true);
	}

	// if we didn't write anything, there shouldn't be any bits left in reservoir.
	assert(!(state->wptr == 0 && state->bitres_len > 0));

	// printf("DEBUG: Returning %zu bytes written to caller.\n", state->wptr);

	return state->wptr;
}

