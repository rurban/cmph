TESTS = $(check_PROGRAMS) cmph_tests cmph_compile_tests cmph_benchmark_tests
check_PROGRAMS = graph_tests select_tests compressed_seq_tests compressed_rank_tests cmph_benchmark_test \
	hash_packed_tests brz_retry_tests
noinst_PROGRAMS = packed_mphf_tests mphf_tests mphf_ordering
EXTRA_DIST = cmph_tests.in cmph_compile_tests.in cmph_compile_run.c compile_run.in

AM_CPPFLAGS = -I$(top_srcdir)/src

cmph_tests: mphf_tests
graph_tests_SOURCES = graph_tests.c
graph_tests_LDADD = ../src/libcmph.la

hash_packed_tests_SOURCES = hash_packed_tests.c
hash_packed_tests_LDADD = ../src/libcmph.la

brz_retry_tests_SOURCES = brz_retry_tests.c
brz_retry_tests_LDADD = ../src/libcmph.la

packed_mphf_tests_SOURCES = packed_mphf_tests.c
packed_mphf_tests_LDADD = ../src/libcmph.la

mphf_tests_SOURCES = mphf_tests.c
mphf_tests_LDADD = ../src/libcmph.la

mphf_ordering_SOURCES = mphf_ordering.c
mphf_ordering_LDADD = ../src/libcmph.la

select_tests_SOURCES = select_tests.c
select_tests_LDADD = ../src/libcmph.la

compressed_seq_tests_SOURCES = compressed_seq_tests.c
compressed_seq_tests_LDADD = ../src/libcmph.la

compressed_rank_tests_SOURCES = compressed_rank_tests.c
compressed_rank_tests_LDADD = ../src/libcmph.la

cmph_benchmark_test_SOURCES = cmph_benchmark_test.c
cmph_benchmark_test_LDADD = ../src/libcmph.la

CLEANFILES = test-suite.log _words _words.mph _words100 _words100.mph \
  _words1000 _words1000.mph _words*.ord _cwords _cwords100 _cwords1000 \
  TAGS cmph_compile_run.o cmph_compile_run \
  bmz.c bmz8.c chm.c brz.c fch.c bdz.c bdz_ph.c chd_ph.c chd.c \
  bdz_ph_crc32.c chd_ph_wyhash.c chd_ph_crc32.c chd_ph_fnv.c \
  bdz_ph_fnv.c fch_jenkins.c bdz_ph_jenkins.c chd_ph_jenkins.c bdz_ph_wyhash.c \
  chd_ph_sdbm.c chd_ph_djb2.c bdz_sdbm.c bdz_ph_djb2.c bdz_ph_sdbm.c
