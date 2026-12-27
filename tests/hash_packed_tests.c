// packed hash states must give the same values as the unpacked ones,
// for the scalar hash and the vector hash.
#include "../src/hash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
	const char *keys[] = {"", "a", "algometry", "hello world", "x1234567890abcdefghij"};
	const int nkeys = (int)(sizeof(keys) / sizeof(keys[0]));
	int bad = 0;
	for (int f = 0; f < CMPH_HASH_COUNT; f++) {
		hash_state_t *state = hash_state_new((CMPH_HASH)f, 10000);
		char *packed = (char *)calloc(1, hash_state_packed_size((CMPH_HASH)f));
		hash_state_pack(state, packed);
		for (int k = 0; k < nkeys; k++) {
			cmph_uint32 len = (cmph_uint32)strlen(keys[k]);
			cmph_uint32 h = hash(state, keys[k], len);
			cmph_uint32 hp = hash_packed(packed, (CMPH_HASH)f, keys[k], len);
			cmph_uint32 v[3], vp[3];
			hash_vector(state, keys[k], len, v);
			hash_vector_packed(packed, (CMPH_HASH)f, keys[k], len, vp);
			if (h != hp || memcmp(v, vp, sizeof(v)) != 0) {
				printf("%s \"%s\": hash %u packed %u\n", cmph_hash_names[f], keys[k], h, hp);
				bad++;
			}
		}
		free(packed);
		hash_state_destroy(state);
	}
	return bad != 0;
}
