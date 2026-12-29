// Made by tools/gen_32oz_face.py: never edit by hand. The places for text on 32oz's page, by id, and
// each one's alignment (op1f_text_set's).
#pragma once
enum { F_MNT, F_MCK, F_MNR, F_AMR, F_MA, F_MAD, F_MB, F_MBD, F_APG, F_AMO, F_A1N, F_A1V, F_A2N, F_A2V, F_A3N, F_A3V, F_T1, F_T2, F_TC, F_T3, F_T4, F_N1, F_N2, F_N4, F_G1N, F_G1V, F_G2N, F_G2A, F_G3N, F_G3V, F_GB, F_LH, F_L1N, F_L1V, F_L2N, F_L2V, F_L3N, F_L3V, F_LW, F_R0, F_R1, F_R2, F_R3, F_R4, F_R5, F_R6, F_RS, F_NMZ, F_NMY, F_NML, F_COUNT };
static const char F_ID[F_COUNT][6] = {"mnt", "mck", "mnr", "amr", "ma", "mad", "mb", "mbd", "apg", "amo", "a1n", "a1v", "a2n", "a2v", "a3n", "a3v", "t1", "t2", "tc", "t3", "t4", "n1", "n2", "n4", "g1n", "g1v", "g2n", "g2a", "g3n", "g3v", "gb", "lh", "l1n", "l1v", "l2n", "l2v", "l3n", "l3v", "lw", "r0", "r1", "r2", "r3", "r4", "r5", "r6", "rs", "nmz", "nmy", "nml"};
static const unsigned char F_ALIGN[F_COUNT] = {2, 0, 2, 2, 0, 0, 0, 0, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 2, 2, 2, 2, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
