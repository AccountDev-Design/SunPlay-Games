/* Codificador ADPCM IMA de 4 bits (lo usa make_audio.py). Devuelve los bytes escritos. */
#include <stdint.h>
static const int16_t S[89] = {7,    8,    9,    10,   11,   12,   13,   14,   16,   17,   19,   21,   23,   25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,   107,  118,
                              130,  143,  157,  173,  190,  209,  230,  253,  279,  307,  337,  371,  408,  449,   494,   544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707, 1878, 2066,
                              2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,  5894,  6484,  7132,  7845,  8630,  9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t I[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
int encode(const int16_t* in, int n, uint8_t* out, int val, int idx) {
  for (int i = 0; i < n; ++i) {
    const int st = S[idx];
    int d = in[i] - val, k = 0;
    if (d < 0) k = 8, d = -d;
    int q = st >> 3, t = st;
    if (d >= t) k |= 4, d -= t, q += st;
    t = st >> 1;
    if (d >= t) k |= 2, d -= t, q += st >> 1;
    t = st >> 2;
    if (d >= t) k |= 1, q += st >> 2;
    val += k & 8 ? -q : q;
    val = val < -32768 ? -32768 : val > 32767 ? 32767 : val;
    idx += I[k & 7];
    idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
    if (i & 1) out[i >> 1] |= (uint8_t)(k << 4);
    else out[i >> 1] = (uint8_t)k;
  }
  return (n + 1) / 2;
}
