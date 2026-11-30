#include "bnn.h"
#include "golden.h"
#include <ap_int.h>
#include <hls_stream.h>

static inline unsigned popcount16(unsigned x)
{
	#pragma HLS INLINE
	x &= 0xFFFFu;
	x = x - ((x >> 1) & 0x5555u);
	x = (x & 0x3333u) + ((x >> 2) & 0x3333u);
	x = (x + (x >> 4)) & 0x0F0Fu;
	return (x + (x >> 8)) & 0x1Fu;
}

static inline int clamp_n(int n)
{
	return (n > MAX_BATCH) ? MAX_BATCH : n;
}

static void layer1(const DTYPE IN[MAX_BATCH * SIZE],
                   hls::stream<ap_uint<128> > &s_l1, int n_img)
{
	#pragma HLS INLINE off
	// One ROM per neuron, so every neuron reads weight word j in the same cycle
	#pragma HLS ARRAY_PARTITION variable=golden_w1 complete dim=1
	#pragma HLS BIND_STORAGE variable=golden_w1 type=rom_1p impl=lutram

	unsigned short acc[128];
	#pragma HLS ARRAY_PARTITION variable=acc complete

	const int n = clamp_n(n_img);
	int j = 0;   // word position within the current image

	L1: for (int t = 0; t < n * SIZE; t++) {
		#pragma HLS PIPELINE II=1
		#pragma HLS LOOP_TRIPCOUNT min=49 max=3136
		unsigned a = (unsigned short)IN[t];   // image b, word j is at b*SIZE + j == t

		ap_uint<128> bits = 0;
		L1_pe: for (int i = 0; i < 128; i++) {
			#pragma HLS UNROLL
			unsigned short prev = (j == 0) ? (unsigned short)0 : acc[i];
			unsigned short sum = prev + popcount16(~(a ^ (unsigned short)golden_w1[i][j]));
			acc[i] = sum;
			// act = 2*sum - 784 > 0  <=>  sum > 392 ; +1 -> bit 0, -1 (including act == 0) -> bit 1
			bits[16 * (i >> 4) + 15 - (i & 15)] = (sum > 392) ? 0 : 1;
		}

		if (j == SIZE - 1) {
			s_l1.write(bits);
			j = 0;
		} else {
			j++;
		}
	}
}

static void layer2(hls::stream<ap_uint<128> > &s_l1,
                   hls::stream<ap_uint<16> > &s_l2, int n_img)
{
	#pragma HLS INLINE off
	// One ROM per PE (dim 2): PE p holds a [4][8] table indexed by (group, word).
	#pragma HLS ARRAY_PARTITION variable=golden_w2 complete dim=2
	#pragma HLS BIND_STORAGE variable=golden_w2 type=rom_1p impl=lutram

	unsigned short acc[16];
	#pragma HLS ARRAY_PARTITION variable=acc complete

	const int n = clamp_n(n_img);
	ap_uint<128> held = 0;   // layer 1 activations of the current image
	int k = 0;               // position within the image: k = g*8 + j, 0..31

	L2: for (int t = 0; t < n * 32; t++) {
		#pragma HLS PIPELINE II=1
		#pragma HLS LOOP_TRIPCOUNT min=32 max=2048
		const int g = k >> 3;
		const int j = k & 7;

		ap_uint<128> v = held;
		if (k == 0) {
			v = s_l1.read();
			held = v;
		}
		ap_uint<16> aw = v >> (16 * j);
		unsigned a = aw.to_uint();

		ap_uint<16> word = 0;
		L2_pe: for (int p = 0; p < 16; p++) {
			#pragma HLS UNROLL
			unsigned short prev = (j == 0) ? (unsigned short)0 : acc[p];
			unsigned short sum = prev + popcount16(~(a ^ (unsigned short)golden_w2[g][p][j]));
			acc[p] = sum;
			// act = 2*sum - 128 > 0  <=>  sum > 64
			word[15 - p] = (sum > 64) ? 0 : 1;
		}

		if (j == 7) {
			s_l2.write(word);
		}

		k = (k == 31) ? 0 : k + 1;
	}
}

static void layer3(hls::stream<ap_uint<16> > &s_l2,
                   ITYPE ys[MAX_BATCH * 10], int n_img)
{
	#pragma HLS INLINE off
	#pragma HLS ARRAY_PARTITION variable=golden_w3 complete dim=1
	#pragma HLS BIND_STORAGE variable=golden_w3 type=rom_1p impl=lutram

	unsigned short acc[10];
	#pragma HLS ARRAY_PARTITION variable=acc complete

	const int n = clamp_n(n_img);

	L3_img: for (int b = 0; b < n; b++) {
		#pragma HLS LOOP_TRIPCOUNT min=1 max=64
		for (int i = 0; i < 10; i++) {
			#pragma HLS UNROLL
			acc[i] = 0;
		}

		L3: for (int j = 0; j < 4; j++) {
			#pragma HLS PIPELINE II=1
			unsigned a = s_l2.read().to_uint();
			L3_pe: for (int i = 0; i < 10; i++) {
				#pragma HLS UNROLL
				acc[i] += popcount16(~(a ^ (unsigned short)golden_w3[i][j]));
			}
		}

		L3_out: for (int i = 0; i < 10; i++) {
			#pragma HLS PIPELINE II=1
			ys[b * 10 + i] = 2 * (int)acc[i] - 64;
		}
	}
}

void bnn(DTYPE IN[MAX_BATCH * SIZE], ITYPE ys[MAX_BATCH * 10], int n_img)
{
	#pragma HLS DATAFLOW

	hls::stream<ap_uint<128> > s_l1("s_l1");
	hls::stream<ap_uint<16> >  s_l2("s_l2");
	#pragma HLS STREAM variable=s_l1 depth=2
	#pragma HLS STREAM variable=s_l2 depth=8

	layer1(IN, s_l1, n_img);
	layer2(s_l1, s_l2, n_img);
	layer3(s_l2, ys, n_img);
}