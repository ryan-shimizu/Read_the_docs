#include "bnn.h"
#include "golden.h"   // weights: golden_w1/w2/w3

static inline unsigned popcount16(unsigned x)
{
	x &= 0xFFFFu;
	x = x - ((x >> 1) & 0x5555u);
	x = (x & 0x3333u) + ((x >> 2) & 0x3333u);
	x = (x + (x >> 4)) & 0x0F0Fu;
	return (x + (x >> 8)) & 0x1Fu;
}

void bnn(DTYPE IN[SIZE], ITYPE ys[10])
{
	// Layer 1: one ROM per neuron (dim 1), so all 128 neurons read their
	// weight word j in the same cycle
	#pragma HLS ARRAY_PARTITION variable=golden_w1 complete dim=1
	#pragma HLS BIND_STORAGE variable=golden_w1 type=rom_1p impl=lutram
	#pragma HLS ARRAY_PARTITION variable=golden_w2 complete dim=1
	#pragma HLS BIND_STORAGE variable=golden_w2 type=rom_1p impl=lutram
	#pragma HLS ARRAY_PARTITION variable=golden_w3 complete dim=1
	#pragma HLS BIND_STORAGE variable=golden_w3 type=rom_1p impl=lutram

	unsigned short acc1[128];  // layer 1 match counts, one per neuron
	unsigned short acc2[64];   // layer 2 match counts
	unsigned short acc3[10];   // layer 3 match counts
	unsigned short l1[8];      // 128 activation bits
	unsigned short l2[4];      // 64 activation bits
	#pragma HLS ARRAY_PARTITION variable=acc1 complete
	#pragma HLS ARRAY_PARTITION variable=acc2 complete
	#pragma HLS ARRAY_PARTITION variable=acc3 complete
	#pragma HLS ARRAY_PARTITION variable=l1 complete
	#pragma HLS ARRAY_PARTITION variable=l2 complete

	// Zero initializing buffers
	for (int i = 0; i < 128; i++) {
		#pragma HLS UNROLL
		acc1[i] = 0;
	}
	for (int i = 0; i < 64; i++) {
		#pragma HLS UNROLL
		acc2[i] = 0;
	}
	for (int i = 0; i < 10; i++) {
		#pragma HLS UNROLL
		acc3[i] = 0;
	}
	for (int k = 0; k < 8; k++) {
		#pragma HLS UNROLL
		l1[k] = 0;
	}
	for (int k = 0; k < 4; k++) {
		#pragma HLS UNROLL
		l2[k] = 0;
	}

	// Each cycle consumes one input word and updates all 128 neurons
	L1: for (int j = 0; j < 49; j++) {
		#pragma HLS PIPELINE II=1
		unsigned a = (unsigned short)IN[j];
		L1_pe: for (int i = 0; i < 128; i++) {
			#pragma HLS UNROLL
			acc1[i] += popcount16(~(a ^ (unsigned short)golden_w1[i][j]));
		}
	}

	L1_act: for (int i = 0; i < 128; i++) {
		#pragma HLS UNROLL
		// act = 2*acc - 784 > 0  <=>  acc > 392 ; +1 -> bit 0, -1 (including act == 0) -> bit 1
		unsigned bit = (acc1[i] > 392) ? 0u : 1u;
		l1[i >> 4] |= bit << (15 - (i & 15));
	}

	L2: for (int j = 0; j < 8; j++) {
		#pragma HLS PIPELINE II=1
		unsigned a = l1[j];
		L2_pe: for (int i = 0; i < 64; i++) {
			#pragma HLS UNROLL
			acc2[i] += popcount16(~(a ^ (unsigned short)golden_w2[i][j]));
		}
	}
	L2_act: for (int i = 0; i < 64; i++) {
		#pragma HLS UNROLL
		// act = 2*acc - 128 > 0  <=>  acc > 64
		unsigned bit = (acc2[i] > 64) ? 0u : 1u;
		l2[i >> 4] |= bit << (15 - (i & 15));
	}
	L3: for (int j = 0; j < 4; j++) {
		#pragma HLS PIPELINE II=1
		unsigned a = l2[j];
		L3_pe: for (int i = 0; i < 10; i++) {
			#pragma HLS UNROLL
			acc3[i] += popcount16(~(a ^ (unsigned short)golden_w3[i][j]));
		}
	}
		L3_out: for (int i = 0; i < 10; i++) {
		#pragma HLS PIPELINE II=1
		ys[i] = 2 * (int)acc3[i] - 64;
	}
}