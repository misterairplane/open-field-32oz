// Made by tools/gen_32oz_face.py: never edit by hand. The places for text on 32oz's page, by id, and
// each one's alignment (op1f_text_set's).
#pragma once
enum { F_PK0N, F_PK0V, F_PK2N, F_PK2V, F_PK1N, F_PK1V, F_PK3N, F_PK3V, F_PNM, F_PED, F_PA, F_PB, F_PHINT, F_ANM, F_AED, F_APG, F_AMO, F_A1N, F_A1V, F_A2N, F_A2V, F_A3N, F_A3V, F_T1, F_T2, F_TC, F_T3, F_T4, F_KK, F_KV, F_KH, F_KI, F_NTL, F_NNM, F_NMZ, F_NMY, F_NB, F_NO, F_NR, F_COUNT };
static const char F_ID[F_COUNT][6] = {"pk0n", "pk0v", "pk2n", "pk2v", "pk1n", "pk1v", "pk3n", "pk3v", "pnm", "ped", "pa", "pb", "phint", "anm", "aed", "apg", "amo", "a1n", "a1v", "a2n", "a2v", "a3n", "a3v", "t1", "t2", "tc", "t3", "t4", "kk", "kv", "kh", "ki", "ntl", "nnm", "nmz", "nmy", "nb", "no", "nr"};
static const unsigned char F_ALIGN[F_COUNT] = {0, 0, 2, 2, 0, 0, 2, 2, 1, 1, 1, 1, 0, 0, 0, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1};
