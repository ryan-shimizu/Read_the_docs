#ifndef __BNN_HEADER_
#define __BNN_HEADER_
#include <iostream>

using namespace std;

#include "ap_int.h"
#define DEBUG 1 



//Yoy can change SIZE and function prototype if needed.
typedef  int16_t DTYPE; // used as an input type
typedef  int ITYPE;                // used as an output type

const int SIZE = 49;
const int MAX_BATCH = 10000;
const int IN_DEPTH = MAX_BATCH * SIZE;
const int YS_DEPTH = MAX_BATCH * 10;

void bnn(DTYPE *IN, ITYPE *ys, int n_img);



#endif
