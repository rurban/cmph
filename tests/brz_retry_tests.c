// brz writes to the output file while building. A failed bucket makes it
// retry, which must not leave the failed attempt or its bucket sizes in the
// file. Small key sets with many seeds hit retries.
#include "../src/cmph.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
	cmph_uint32 keys[] = {2184764, 1882984, 1170551};
	const cmph_uint32 nkeys = 3;
	const char *file = "brz_retry_tests.mph";
	int bad = 0;
	for (unsigned seed = 1; seed <= 300; seed++) {
		srand(seed);
		cmph_io_adapter_t *source = cmph_io_struct_vector_adapter(keys,
			(cmph_uint32)sizeof(cmph_uint32), 0, (cmph_uint32)sizeof(cmph_uint32), nkeys);
		cmph_config_t *config = cmph_config_new(source);
		cmph_config_set_algo(config, CMPH_BRZ);
		FILE *f = fopen(file, "wb");
		cmph_config_set_mphf_fd(config, f);
		cmph_t *mphf = cmph_new(config);
		cmph_config_destroy(config);
		if (!mphf) {
			fclose(f);
			cmph_io_struct_vector_adapter_destroy(source);
			continue; // all attempts failed: nothing was promised
		}
		cmph_dump(mphf, f);
		cmph_destroy(mphf);
		fclose(f);

		f = fopen(file, "rb");
		mphf = cmph_load(f);
		fclose(f);
		unsigned seen = 0;
		for (cmph_uint32 i = 0; i < nkeys; i++) {
			cmph_uint32 h = cmph_search(mphf, (const char *)(keys + i), (cmph_uint32)sizeof(cmph_uint32));
			if (h < nkeys)
				seen |= 1u << h;
		}
		if (seen != (1u << nkeys) - 1) {
			printf("seed %u: not a minimal perfect hash after load\n", seed);
			bad++;
		}
		cmph_destroy(mphf);
		cmph_io_struct_vector_adapter_destroy(source);
	}
	remove(file);
	return bad != 0;
}
