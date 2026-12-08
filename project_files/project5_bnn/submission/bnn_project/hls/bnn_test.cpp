#include "bnn.h"
#include "golden.h"      // golden_inputs, golden_outputs, golden_labels, N_SAMPLES, IN_WORDS
#include <stdio.h>
#include <iostream>
#include <string>

using namespace std;

static_assert(IN_WORDS == SIZE, "golden.h and bnn.h disagree on the packed image size");

int verify_output(string name, const int golden[10], const ITYPE predicted[10]) {
    cout << "-----------------------------------------------------------" << endl;
    cout << "Verifying the sample: " << name << endl;

    int PASS = 1;
    for (int i = 0; i < 10; i++) {
        if (golden[i] != predicted[i]) {
            PASS = 0;
            cout << "Wrong output [" << i << "]: Expected: " << golden[i]
                 << " Obtained: " << predicted[i] << endl;
        }
    }

    cout << "Sample: " << name << (PASS ? " PASSED" : " FAILED") << endl;
    return PASS;
}

int argmax10(const ITYPE v[10]) {
    int best = 0;
    for (int i = 1; i < 10; i++)
        if (v[i] > v[best]) best = i;
    return best;
}

int main()
{
    static DTYPE in[MAX_BATCH * SIZE];
    static ITYPE out[MAX_BATCH * 10];

    int n_pass = 0;
    int n_correct = 0;   // predictions that match the true label

    // One call to bnn() processes up to MAX_BATCH images
    for (int base = 0; base < N_SAMPLES; base += MAX_BATCH) {
        int n = N_SAMPLES - base;
        if (n > MAX_BATCH) n = MAX_BATCH;

        for (int k = 0; k < n * SIZE; k++) {
            in[k] = golden_inputs[base * IN_WORDS + k];
        }
        for (int k = 0; k < n * 10; k++) {
            out[k] = 0;
        }

        bnn(in, out, n);

        for (int s = 0; s < n; s++) {
            int idx = base + s;
            n_pass += verify_output("Sample " + to_string(idx), &golden_outputs[idx * 10], &out[s * 10]);

            int pred = argmax10(&out[s * 10]);
            cout << "True label: " << golden_labels[idx] << "  Predicted: " << pred << endl;
            if (pred == golden_labels[idx]) n_correct++;
        }
    }

    cout << "===========================================================" << endl;
    cout << n_pass << " / " << N_SAMPLES << " samples matched the golden outputs" << endl;
    cout << n_correct << " / " << N_SAMPLES << " predictions matched the true labels" << endl;

    return (n_pass == N_SAMPLES) ? 0 : 1;
}