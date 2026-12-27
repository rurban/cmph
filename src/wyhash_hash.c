#include "wyhash_hash.h"
#include "hash.h"
#include <stdlib.h>
#include <stdint.h>
#ifdef WIN32
#define _USE_MATH_DEFINES //For M_LOG2E
#endif
#include <math.h>
#include <limits.h>
#include <string.h>
#include "wyhash.h"

//#define DEBUG
#include "debug.h"

#define hashsize(n) ((cmph_uint32)1<<(n))
#define hashmask(n) (hashsize(n)-1)

/*
   --------------------------------------------------------------------
   hash() -- hash a variable-length key into a 32-bit value
k       : the key (the unaligned variable-length array of bytes)
len     : the length of the key, counting by bytes
initval : can be any 4-byte value
--------------------------------------------------------------------
 */
hash_state_t *wyhash_state_new(cmph_uint32 size) //size of hash table
{
	hash_state_t *state = (hash_state_t *)malloc(sizeof(hash_state_t));
        if (!state) return NULL;
	if (size > 0) state->seed = (cmph_uint32)rand(); // not % size: tiny sets need many seeds
	else state->seed = 0;
	DEBUGP("Initializing wyhash hash with seed %u\n", state->seed);
	return state;
}
void wyhash_state_destroy(hash_state_t *state)
{
	free(state);
}

static inline void __wyhash_hash_vector(cmph_uint32 seed, const unsigned char *k, cmph_uint32 len, cmph_uint32 * hashes)
{
        uint64_t *hashes64 = (uint64_t*) hashes;
        const uint64_t secret[4] = { _wyp[0],_wyp[1],_wyp[2],_wyp[3] };
        const uint8_t *p = (const uint8_t *)k;
        seed ^= secret[0];
        uint64_t a, b;
        if(_likely_(len<=16)){
                if(_likely_(len>=4)){
                        a=(_wyr4(p)<<32)|_wyr4(p+((len>>3)<<2));
                        b=(_wyr4(p+len-4)<<32)|_wyr4(p+len-4-((len>>3)<<2));
                }
                else if(_likely_(len>0)){
                        a=_wyr3(p,len); b=0;
                }
                else a=b=0;
        }
        else {
                size_t i=len;
                if(_unlikely_(i>48)){
                        uint64_t see1=seed, see2=seed;
                        do {
                                seed=_wymix(_wyr8(p)^secret[1],_wyr8(p+8)^seed);
                                see1=_wymix(_wyr8(p+16)^secret[2],_wyr8(p+24)^see1);
                                see2=_wymix(_wyr8(p+32)^secret[3],_wyr8(p+40)^see2);
                                p+=48; i-=48;
                        } while (_likely_(i>48));
                        seed^=see1^see2;
                }
                while(_unlikely_(i>16)){
                        seed=_wymix(_wyr8(p)^secret[1],_wyr8(p+8)^seed);
                        i-=16; p+=16;
                }
                a=_wyr8(p+i-16);  b=_wyr8(p+i-8);
        }
        hashes64[0] = _wymix(secret[1]^len,_wymix(a^secret[1], b^seed));
        hashes[2] = (uint32_t)_wymix(b^secret[1], a^seed);

        //wyhash(k, keylen, seed, (cmph_uint64*)hashes); // not enough hashes
}

cmph_uint32 wyhash_hash(hash_state_t *state, const char *k, cmph_uint32 keylen)
{
	cmph_uint32 hashes[3];
	__wyhash_hash_vector(state->seed, (const unsigned char*)k, keylen, hashes);
	return hashes[2];
}

void wyhash_hash_vector_(hash_state_t *state, const char *k, cmph_uint32 keylen, cmph_uint32 * hashes)
{
	__wyhash_hash_vector(state->seed, (const unsigned char*)k, keylen, hashes);
}

void wyhash_state_dump(hash_state_t *state, char **buf, cmph_uint32 *buflen)
{
	*buflen = sizeof(cmph_uint32);
	*buf = (char *)malloc(sizeof(cmph_uint32));
	if (!*buf)
	{
		*buflen = UINT_MAX;
		return;
	}
	memcpy(*buf, &(state->seed), sizeof(cmph_uint32));
	DEBUGP("Dumped wyhash state with seed %u\n", state->seed);
	return;
}

//hash_state_t *wyhash_state_copy(hash_state_t *src_state)
//{
//	hash_state_t *dest_state = (hash_state_t *)malloc(sizeof(hash_state_t));
//	dest_state->hashfunc = src_state->hashfunc;
//	dest_state->seed = src_state->seed;
//	return dest_state;
//}

hash_state_t *wyhash_state_load(const char *buf)
{
	hash_state_t *state = (hash_state_t *)malloc(sizeof(hash_state_t));
        const unsigned char *p = (const unsigned char *)buf;
        if ((long)buf % 4)
                state->seed = (p[3] << 24) | (p[2] << 16) | (p[1] << 8) | p[0];
        else
                state->seed = *(cmph_uint32 *)buf;
	state->hashfunc = CMPH_HASH_WYHASH;
	DEBUGP("Loaded wyhash state with seed %u\n", state->seed);
	return state;
}


/** \fn void wyhash_state_pack(hash_state_t *state, void *wyhash_packed);
 *  \brief Support the ability to pack a wyhash function into a preallocated contiguous memory space pointed by wyhash_packed.
 *  \param state points to the wyhash function
 *  \param wyhash_packed pointer to the contiguous memory area used to store the wyhash function. The size of wyhash_packed must be at least wyhash_state_packed_size()
 */
void wyhash_state_pack(hash_state_t *state, void *wyhash_packed)
{
	if (state && wyhash_packed)
	{
		memcpy(wyhash_packed, &(state->seed), sizeof(cmph_uint32));
	}
}

/** \fn cmph_uint32 wyhash_state_packed_size(hash_state_t *state);
 *  \brief Return the amount of space needed to pack a wyhash function.
 *  \return the size of the packed function or zero for failures
 */
cmph_uint32 wyhash_state_packed_size(void)
{
	return sizeof(cmph_uint32);
}


/** \fn cmph_uint32 wyhash_hash_packed(void *wyhash_packed, const char *k, cmph_uint32 keylen);
 *  \param wyhash_packed is a pointer to a contiguous memory area
 *  \param key is a pointer to a key
 *  \param keylen is the key length
 *  \return an integer that represents a hash value of 32 bits.
 */
cmph_uint32 wyhash_hash_packed(void *wyhash_packed, const char *k, cmph_uint32 keylen)
{
	cmph_uint32 hashes[3];
	__wyhash_hash_vector(*((cmph_uint32 *)wyhash_packed), (const unsigned char*)k, keylen, hashes);
	return hashes[2];
}

/** \fn wyhash_hash_vector_packed(void *wyhash_packed, const char *k, cmph_uint32 keylen, cmph_uint32 * hashes);
 *  \param wyhash_packed is a pointer to a contiguous memory area
 *  \param key is a pointer to a key
 *  \param keylen is the key length
 *  \param hashes is a pointer to a memory large enough to fit three 32-bit integers.
 */
void wyhash_hash_vector_packed(void *wyhash_packed, const char *k, cmph_uint32 keylen, cmph_uint32 * hashes)
{
	__wyhash_hash_vector(*((cmph_uint32 *)wyhash_packed), (const unsigned char*)k, keylen, hashes);
}

/* TODO: optimize without vector */
void wyhash_prep_compile(char do_vector, FILE* out) {
	(void)do_vector;
	fprintf(out,
"#include \"wyhash.h\"\n"
"/* wyhash_hash */\n"
"static inline void wyhash_hash_vector(uint32_t seed, const unsigned char *k, uint32_t len, uint32_t *hashes) {\n"
"    uint64_t *hashes64 = (uint64_t*) hashes;\n"
"    const uint64_t secret[4] = { _wyp[0],_wyp[1],_wyp[2],_wyp[3] };\n"
"    const uint8_t *p = (const uint8_t *)k;\n"
"    seed ^= secret[0];\n"
"    uint64_t a, b;\n"
"    if(_likely_(len<=16)){\n"
"        if(_likely_(len>=4)){\n"
"            a=(_wyr4(p)<<32)|_wyr4(p+((len>>3)<<2));\n"
"            b=(_wyr4(p+len-4)<<32)|_wyr4(p+len-4-((len>>3)<<2));\n"
"        }\n"
"        else if(_likely_(len>0)){\n"
"            a=_wyr3(p,len); b=0;\n"
"        }\n"
"        else a=b=0;\n"
"    }\n"
"    else {\n"
"        size_t i=len; \n"
"        if(_unlikely_(i>48)){\n"
"            uint64_t see1=seed, see2=seed;\n"
"            do {\n"
"                seed=_wymix(_wyr8(p)^secret[1],_wyr8(p+8)^seed);\n"
"                see1=_wymix(_wyr8(p+16)^secret[2],_wyr8(p+24)^see1);\n"
"                see2=_wymix(_wyr8(p+32)^secret[3],_wyr8(p+40)^see2);\n"
"                p+=48; i-=48;\n"
"            } while (_likely_(i>48));\n"
"            seed^=see1^see2;\n"
"        }\n"
"        while(_unlikely_(i>16)){\n"
"            seed=_wymix(_wyr8(p)^secret[1],_wyr8(p+8)^seed);\n"
"            i-=16; p+=16;\n"
"        }\n"
"        a=_wyr8(p+i-16);  b=_wyr8(p+i-8);\n"
"    }\n"
"    hashes64[0] = _wymix(secret[1]^len,_wymix(a^secret[1], b^seed));\n"
"    hashes[2] = (uint32_t)_wymix(b^secret[1], a^seed);\n"
"}\n"
"\n");
}
void wyhash_state_compile_seed(int i, cmph_uint32 seed, char do_vector, FILE* out) {
    if (!do_vector) {
	fprintf(out,
               "uint32_t wyhash_hash_%d(const unsigned char *key, uint32_t keylen) {\n"
	       "    uint32_t hashes[3];\n"
	       "    wyhash_hash_vector(%uU, key, keylen, hashes);\n"
	       "    return hashes[2];\n"
	       "}\n", i, seed);
    }
    return;
}
