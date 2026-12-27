#include "graph.h"
#include "chm.h"
#include "cmph_structs.h"
#include "chm_structs.h"
#include "hash.h"
#include "bitbool.h"
#include "compile.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>

//#define DEBUG
#include "debug.h"

static int chm_gen_edges(cmph_config_t *mph);
static void chm_traverse(chm_config_data_t *chm, cmph_uint8 *visited, cmph_uint32 v);

chm_config_data_t *chm_config_new(void)
{
	chm_config_data_t *chm = NULL;
	chm = (chm_config_data_t *)malloc(sizeof(chm_config_data_t));
        if (!chm) return NULL;
	memset(chm, 0, sizeof(chm_config_data_t));
	//chm->hashfuncs[0] = CMPH_HASH_JENKINS;
	//chm->hashfuncs[1] = CMPH_HASH_JENKINS;
	//mph->nhashfuncs = 1;
	chm->g = NULL;
	chm->graph = NULL;
	chm->hashes = NULL;
	return chm;
}
void chm_config_destroy(cmph_config_t *mph)
{
	chm_config_data_t *data = (chm_config_data_t *)mph->data;
	if (!data)
		return;
	DEBUGP("Destroying algorithm dependent data\n");
	if (data->graph)
		graph_destroy(data->graph);
	free(data->g);
	free(data->hashes);
	free(data);
}

// support 2 independent hash functions, but mostly just one for both
void chm_config_set_hashfuncs(cmph_config_t *mph, CMPH_HASH *hashfuncs)
{
	CMPH_HASH *hashptr = hashfuncs;
	cmph_uint32 i = 0;
	while (*hashptr != CMPH_HASH_COUNT)
	{
		if (i >= 2) break; // chm uses two hash functions
		mph->hashfuncs[i] = *hashptr;
		DEBUGP("Set %d%s hashfunc to %s\n", i+1,
		       i==0 ? "st" : i==1 ? "nd" : i==2 ? "rd" : "th", cmph_hash_names[*hashptr]);
		++i, ++hashptr;
	}
	if (i >= 2) {
		if (mph->hashfuncs[0] == mph->hashfuncs[1])
			mph->nhashfuncs = 1;
		else
			mph->nhashfuncs = 2;
	} else {
		mph->hashfuncs[1] = mph->hashfuncs[0];
		mph->nhashfuncs = 1;
	}
}

cmph_t *chm_new(cmph_config_t *mph, double c)
{
	cmph_t *mphf = NULL;
	chm_data_t *chmf = NULL;

	cmph_uint32 i;
	cmph_uint32 iterations = 20;
	cmph_uint8 *visited = NULL;
	chm_config_data_t *chm = (chm_config_data_t *)mph->data;
	chm->m = mph->key_source->nkeys;
	if (c == 0) c = 2.09;
	chm->n = (cmph_uint32)ceil(c * mph->key_source->nkeys);
	DEBUGP("m (edges): %u n (vertices): %u c: %f\n", chm->m, chm->n, c);
#ifdef DEBUG
	if (mph->nhashfuncs == 1) {
		DEBUGP("Same hash functions, use %s hash_vector\n",
		       cmph_hash_names[mph->hashfuncs[0]]);
	}
	else {
	    DEBUGP("Different hash functions, use seperate hash calls\n");
	}
#endif
	chm->graph = graph_new(chm->n, chm->m);
	DEBUGP("Created graph\n");

	chm->hashes = (hash_state_t **)malloc(sizeof(hash_state_t *)*3);

	for(i = 0; i < 3; ++i) chm->hashes[i] = NULL;
	//Mapping step
	if (mph->verbosity)
		fprintf(stderr, "Entering mapping step for mph creation of %u keys with graph sized %u\n", chm->m, chm->n);
	while(1)
	{
		int ok;
		chm->hashes[0] = hash_state_new(mph->hashfuncs[0], chm->n);
		if (mph->nhashfuncs > 1)
			chm->hashes[1] = hash_state_new(mph->hashfuncs[1], chm->n);
		ok = chm_gen_edges(mph);
		if (!ok)
		{
			--iterations;
			hash_state_destroy(chm->hashes[0]);
			chm->hashes[0] = NULL;
			if (mph->nhashfuncs > 1) {
				hash_state_destroy(chm->hashes[1]);
				chm->hashes[1] = NULL;
			}
			DEBUGP("%u iterations remaining\n", iterations);
			if (mph->verbosity)
				fprintf(stderr, "Acyclic graph creation failure - %u iterations remaining\n", iterations);
			if (iterations == 0) break;
		}
		else break;
	}
	if (iterations == 0)
		return NULL;

	//Assignment step
	if (mph->verbosity)
		fprintf(stderr, "Starting assignment step\n");
	DEBUGP("Assignment step\n");
 	visited = (cmph_uint8 *)malloc((size_t)(chm->n/8 + 1));
	memset(visited, 0, (size_t)(chm->n/8 + 1));
	free(chm->g);
	chm->g = (cmph_uint32 *)malloc(chm->n * sizeof(cmph_uint32));
	assert(chm->g);
	for (i = 0; i < chm->n; ++i)
	{
	        if (!GETBIT(visited,i))
		{
			chm->g[i] = 0;
			chm_traverse(chm, visited, i);
		}
	}
	graph_destroy(chm->graph);
	free(visited);
	chm->graph = NULL;

	mphf = (cmph_t *)malloc(sizeof(cmph_t));
	mphf->algo = mph->algo;
	mphf->o = NULL;
	chmf = (chm_data_t *)malloc(sizeof(chm_data_t));
	chmf->g = chm->g;
	chm->g = NULL; //transfer memory ownership
	chmf->hashes = chm->hashes;
	chm->hashes = NULL; //transfer memory ownership
	chmf->nhashes = mph->nhashfuncs;
	chmf->n = chm->n;
	chmf->m = chm->m;
	mphf->data = chmf;
	mphf->size = chm->m;
	DEBUGP("Successfully generated minimal perfect hash\n");
	if (mph->verbosity)
		fprintf(stderr, "Successfully generated minimal perfect hash function\n");
	return mphf;
}

static void chm_traverse(chm_config_data_t *chm, cmph_uint8 *visited, cmph_uint32 v)
{

	graph_iterator_t it = graph_neighbors_it(chm->graph, v);
	cmph_uint32 neighbor = 0;
	SETBIT(visited,v);

	DEBUGP("Visiting vertex %u\n", v);
	while((neighbor = graph_next_neighbor(chm->graph, &it)) != GRAPH_NO_NEIGHBOR)
	{
		DEBUGP("Visiting neighbor %u\n", neighbor);
		if(GETBIT(visited,neighbor)) continue;
		DEBUGP("Visiting neighbor %u\n", neighbor);
		DEBUGP("Visiting edge %u->%u with id %u\n", v, neighbor, graph_edge_id(chm->graph, v, neighbor));
		chm->g[neighbor] = graph_edge_id(chm->graph, v, neighbor) - chm->g[v];
		DEBUGP("g is %u (%u - %u mod %u)\n", chm->g[neighbor], graph_edge_id(chm->graph, v, neighbor), chm->g[v], chm->m);
		chm_traverse(chm, visited, neighbor);
	}
}

static int chm_gen_edges(cmph_config_t *mph)
{
	cmph_uint32 e;
	chm_config_data_t *chm = (chm_config_data_t *)mph->data;
	int cycles = 0;

	DEBUGP("Generating edges for %u vertices with hash functions %s and %s\n", chm->n,
               cmph_hash_names[mph->hashfuncs[0]], cmph_hash_names[mph->hashfuncs[1]]);
	graph_clear_edges(chm->graph);
	mph->key_source->rewind(mph->key_source->data);
	for (e = 0; e < mph->key_source->nkeys; ++e)
	{
		cmph_uint32 h1, h2;
		cmph_uint32 keylen;
		char *key;

		mph->key_source->read(mph->key_source->data, &key, &keylen);
		if (mph->nhashfuncs > 1) {
			h1 = hash(chm->hashes[0], key, keylen) % chm->n;
			h2 = hash(chm->hashes[1], key, keylen) % chm->n;
		} else {
			cmph_uint32 hashes[3];
			hash_vector(chm->hashes[0], key, keylen, hashes);
			h1 = hashes[0] % chm->n;
			h2 = hashes[1] % chm->n;
		}
		if (h1 == h2) if (++h2 >= chm->n) h2 = 0;
		if (h1 == h2)
		{
			if (mph->verbosity)
				fprintf(stderr, "Self loop for key %u\n", e);
			mph->key_source->dispose(key);
			return 0;
		}
		DEBUGP("Adding edge: %u -> %u for key %.*s\n", h1, h2, (int)keylen, key);
		mph->key_source->dispose(key);
		graph_add_edge(chm->graph, h1, h2);
	}
	cycles = graph_is_cyclic(chm->graph);
	if (mph->verbosity && cycles)
		fprintf(stderr, "Cyclic graph generated\n");
	DEBUGP("Looking for cycles: %u\n", cycles);

	return ! cycles;
}

int chm_compile(cmph_t *mphf, cmph_config_t *mph, FILE *out)
{
	chm_data_t *data = (chm_data_t *)mphf->data;
	char g_name[24];
	char do_vector = mph->nhashfuncs == 1 ||
		mph->hashfuncs[0] == mph->hashfuncs[1];
	//chm_config_data_t *config = (chm_config_data_t *)mph->data;
	DEBUGP("Compiling chm\n");
	hash_state_compile(data->nhashes, data->hashes, do_vector, out);
	// single hash: jenkins_hash_%d
	// hash_vector: jenkins_hash_vector
	snprintf(g_name, sizeof(g_name)-1, "_%s_g", mph->c_prefix);
	uint32_compile(out, g_name, data->g, data->n);
	fprintf(out, "\nuint32_t %s_search(const char* key, uint32_t keylen) {\n", mph->c_prefix);
	fprintf(out, "    /* n: %u */\n", data->n);
	fprintf(out, "    /* m: %u */\n", data->m);
	fprintf(out, "    uint32_t h1, h2;\n");
	if (!do_vector) {
		fprintf(out, "    h1 = %s_hash_0((const unsigned char*)key, keylen) %% %u;\n",
		       cmph_hash_names[mph->hashfuncs[0]], data->n);
		fprintf(out, "    h2 = %s_hash_1((const unsigned char*)key, keylen) %% %u;\n",
		       cmph_hash_names[mph->hashfuncs[1]], data->n);
	}
	else {
		fprintf(out, "    uint32_t hv[3];\n");
		fprintf(out, "    %s_hash_vector(%uU, (const unsigned char*)key, keylen, hv);\n",
		       cmph_hash_names[mph->hashfuncs[0]], data->hashes[0]->seed);
		fprintf(out, "    h1 = hv[0] %% %u;\n", data->n);
		fprintf(out, "    h2 = hv[1] %% %u;\n", data->n);
	}
	//DEBUGP("key: %s h1: %u h2: %u\n", key, h1, h2);
	fprintf(out, "    if (h1 == h2 && ++h2 >= %u) h2 = 0;\n", data->n);
	//DEBUGP("key: %s g[h1]: %u g[h2]: %u edges: %u\n", key, chm->g[h1], chm->g[h2], chm->m);
	fprintf(out, "    return (%s[h1] + %s[h2]) %% %u;\n", g_name, g_name, data->m);
	fprintf(out, "};\n");
	fprintf(out, "uint32_t %s_order(uint32_t i) {\n", mph->c_prefix);
	fprintf(out, "    // illegal to use with CHM\n");
	fprintf(out, "    return i;\n}\n");
	fprintf(out, "uint32_t %s_size(void) {\n", mph->c_prefix);
	fprintf(out, "    return %u;\n}\n", data->m);
	fclose(out);
	return 1;
}
int chm_dump(cmph_t *mphf, FILE *fd)
{
	char *buf = NULL;
	cmph_uint32 buflen;
	chm_data_t *data = (chm_data_t *)mphf->data;
	cmph_uint32 nhashes = data->nhashes;
	size_t nwrite;

	__cmph_dump(mphf, fd);

	nwrite = fwrite(&nhashes, sizeof(cmph_uint32), (size_t)1, fd);
        CHECK_FWRITE(nwrite, 1);
	for (cmph_uint32 i = 0; i < nhashes; i++) {
		char name[24];
		snprintf(name, sizeof(name)-1, "chm->hashes[%u]", i & 0xff);
		hash_state_dump(data->hashes[i], name, &buf, &buflen);
		DEBUGP("Dumping hash state %d with %u bytes to disk\n", i, buflen);
		nwrite = fwrite(&buflen, sizeof(cmph_uint32), (size_t)1, fd);
		CHECK_FWRITE(nwrite, 1);
		nwrite = fwrite(buf, (size_t)buflen, (size_t)1, fd);
		CHECK_FWRITE(nwrite, 1);
		free(buf);
	}

	nwrite = fwrite(&(data->n), sizeof(cmph_uint32), (size_t)1, fd);
        CHECK_FWRITE(nwrite, 1);
	nwrite = fwrite(&(data->m), sizeof(cmph_uint32), (size_t)1, fd);
        CHECK_FWRITE(nwrite, 1);

	nwrite = fwrite(data->g, sizeof(cmph_uint32)*data->n, (size_t)1, fd);
        CHECK_FWRITE(nwrite, 1);
#ifdef DEBUG
	fprintf(stderr, "G: ");
	for (cmph_uint32 i = 0; i < data->n; ++i) fprintf(stderr, "%u ", data->g[i]);
	fprintf(stderr, "\n");
#endif
	return 1;
}

void chm_load(FILE *f, cmph_t *mphf)
{
	cmph_uint32 nhashes;
	char *buf = NULL;
	cmph_uint32 buflen;
	cmph_uint32 i;
	chm_data_t *chm = (chm_data_t *)calloc(1, sizeof(chm_data_t));
	size_t nread;
	DEBUGP("Loading chm mphf\n");
	mphf->data = chm;
	nread = fread(&nhashes, sizeof(cmph_uint32), (size_t)1, f);
        CHECK_FREAD(nread, 1);
	if (nhashes < 1 || nhashes > 2) {
		fprintf(stderr, "Illegal CHM mph file with %u nhashes\n", nhashes);
		free(chm);
		mphf->size = 0;
		return;
	}
	chm->hashes = (hash_state_t **)malloc(sizeof(hash_state_t *)*(nhashes + 1));
	chm->hashes[nhashes] = NULL;
	chm->nhashes = nhashes;
	DEBUGP("Reading %u hashes\n", nhashes);
	for (i = 0; i < nhashes; ++i)
	{
		hash_state_t *state = NULL;
		char name[24];
		snprintf(name, sizeof(name)-1, "chm->hashes[%u]", i & 0xff);
		nread = fread(&buflen, sizeof(cmph_uint32), (size_t)1, f);
                CHECK_FREAD(nread, 1);
		DEBUGP("Hash state has %u bytes\n", buflen);
		buf = (char *)malloc((size_t)buflen);
		nread = fread(buf, (size_t)buflen, (size_t)1, f);
                CHECK_FREAD(nread, 1);
		state = hash_state_load(buf, name);
		chm->hashes[i] = state;
		free(buf);
	}

	DEBUGP("Reading m and n\n");
	nread = fread(&(chm->n), sizeof(cmph_uint32), (size_t)1, f);
        CHECK_FREAD(nread, 1);
	nread = fread(&(chm->m), sizeof(cmph_uint32), (size_t)1, f);
        CHECK_FREAD(nread, 1);

	chm->g = (cmph_uint32 *)malloc(sizeof(cmph_uint32)*chm->n);
	nread = fread(chm->g, chm->n*sizeof(cmph_uint32), (size_t)1, f);
        CHECK_FREAD(nread, 1);
#ifdef DEBUG
	fprintf(stderr, "G: ");
	for (i = 0; i < chm->n; ++i) fprintf(stderr, "%u ", chm->g[i]);
	fprintf(stderr, "\n");
#endif
	return;
}


cmph_uint32 chm_search(cmph_t *mphf, const char *key, cmph_uint32 keylen)
{
	chm_data_t *chm = (chm_data_t *)mphf->data;
	cmph_uint32 h1, h2, hv[3];
	if (chm->nhashes > 1) {
		h1 = hash(chm->hashes[0], key, keylen) % chm->n;
		h2 = hash(chm->hashes[1], key, keylen) % chm->n;
	} else {
		hash_vector(chm->hashes[0], key, keylen, hv);
		h1 = hv[0] % chm->n;
		h2 = hv[1] % chm->n;
	}
	DEBUGP("key: %.*s h1: %u h2: %u\n", (int)keylen, key, h1, h2);
	if (h1 == h2 && ++h2 >= chm->n) h2 = 0;
	DEBUGP("key: %.*s g[h1]: %u g[h2]: %u edges: %u\n", (int)keylen, key, chm->g[h1], chm->g[h2], chm->m);
	return (chm->g[h1] + chm->g[h2]) % chm->m;
}
void chm_destroy(cmph_t *mphf)
{
	chm_data_t *data = (chm_data_t *)mphf->data;
	free(data->g);
	hash_state_destroy(data->hashes[0]);
	if (data->nhashes > 1)
		hash_state_destroy(data->hashes[1]);
	free(data->hashes);
	free(data);
	free(mphf);
}

/** \fn void chm_pack(cmph_t *mphf, void *packed_mphf);
 *  \brief Support the ability to pack a perfect hash function into a preallocated contiguous memory space pointed by packed_mphf.
 *  \param mphf pointer to the resulting mphf
 *  \param packed_mphf pointer to the contiguous memory area used to store the resulting mphf. The size of packed_mphf must be at least cmph_packed_size()
 */
void chm_pack(cmph_t *mphf, void *packed_mphf)
{
	chm_data_t *data = (chm_data_t *)mphf->data;
	cmph_uint8 * ptr = (cmph_uint8 *)packed_mphf;

	// packing h1 type
	CMPH_HASH h1_type = hash_get_type(data->hashes[0]);
	*((cmph_uint32 *) ptr) = h1_type;
	ptr += sizeof(cmph_uint32);

	// packing h1
	hash_state_pack(data->hashes[0], ptr);
	ptr += hash_state_packed_size(h1_type);

	// packing h2 type, CMPH_HASH_COUNT if h1 is used as hash_vector
	CMPH_HASH h2_type = data->nhashes > 1 ? hash_get_type(data->hashes[1]) : CMPH_HASH_COUNT;
	*((cmph_uint32 *) ptr) = h2_type;
	ptr += sizeof(cmph_uint32);

	// packing h2
	if (data->nhashes > 1)
		hash_state_pack(data->hashes[1], ptr);
	ptr += hash_state_packed_size(h2_type);

	// packing n
	*((cmph_uint32 *) ptr) = data->n;
	ptr += sizeof(data->n);

	// packing m
	*((cmph_uint32 *) ptr) = data->m;
	ptr += sizeof(data->m);

	// packing g
	memcpy(ptr, data->g, sizeof(cmph_uint32)*data->n);
}

/** \fn cmph_uint32 chm_packed_size(cmph_t *mphf);
 *  \brief Return the amount of space needed to pack mphf.
 *  \param mphf pointer to a mphf
 *  \return the size of the packed function or zero for failures
 */
cmph_uint32 chm_packed_size(cmph_t *mphf)
{
	chm_data_t *data = (chm_data_t *)mphf->data;
	CMPH_HASH h1_type = hash_get_type(data->hashes[0]);
	CMPH_HASH h2_type = data->nhashes > 1 ? hash_get_type(data->hashes[1]) : CMPH_HASH_COUNT;

	return (cmph_uint32)(sizeof(CMPH_ALGO) + hash_state_packed_size(h1_type) + hash_state_packed_size(h2_type) +
			4*sizeof(cmph_uint32) + sizeof(cmph_uint32)*data->n);
}

/** cmph_uint32 chm_search(void *packed_mphf, const char *key, cmph_uint32 keylen);
 *  \brief Use the packed mphf to do a search.
 *  \param  packed_mphf pointer to the packed mphf
 *  \param key key to be hashed
 *  \param keylen key legth in bytes
 *  \return The mphf value
 */
cmph_uint32 chm_search_packed(void *packed_mphf, const char *key, cmph_uint32 keylen)
{
	cmph_uint8 *h1_ptr = (cmph_uint8 *)packed_mphf;
	CMPH_HASH h1_type  = (CMPH_HASH)(*((cmph_uint32 *)h1_ptr));
	h1_ptr += 4;

	cmph_uint8 *h2_ptr = h1_ptr + hash_state_packed_size(h1_type);
	CMPH_HASH h2_type  = (CMPH_HASH)(*((cmph_uint32 *)h2_ptr));
	h2_ptr += 4;

	cmph_uint32 *g_ptr = (cmph_uint32 *)(h2_ptr + hash_state_packed_size(h2_type));

	cmph_uint32 n = *g_ptr++;
	cmph_uint32 m = *g_ptr++;

	cmph_uint32 h1, h2;
	if (h2_type != CMPH_HASH_COUNT) {
		h1 = hash_packed(h1_ptr, h1_type, key, keylen) % n;
		h2 = hash_packed(h2_ptr, h2_type, key, keylen) % n;
	} else {
		cmph_uint32 hv[3];
		hash_vector_packed(h1_ptr, h1_type, key, keylen, hv);
		h1 = hv[0] % n;
		h2 = hv[1] % n;
	}
	DEBUGP("key: %.*s h1: %u h2: %u\n", (int)keylen, key, h1, h2);
	if (h1 == h2 && ++h2 >= n) h2 = 0;
	DEBUGP("key: %.*s g[h1]: %u g[h2]: %u edges: %u\n", (int)keylen, key, g_ptr[h1], g_ptr[h2], m);
	return (g_ptr[h1] + g_ptr[h2]) % m;
}
