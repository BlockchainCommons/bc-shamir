//
//  test.c
//
//  Copyright © 2020 by Blockchain Commons, LLC
//  Licensed under the "BSD-2-Clause Plus Patent License"
//

#include <stdio.h>
#include <string.h>
#include <assert.h>

#include "../src/bc-shamir.h"
#include "../src/interpolate.h"  // internal; included here to regression-test its bounds check
#include "test-utils.h"

static size_t _test_split_secret(const char* secret, uint8_t threshold, uint8_t share_count, char** output_shares) {
  uint8_t* secret_data;
  size_t secret_len = hex_to_data(secret, &secret_data);
  size_t result_len = share_count * secret_len;
  uint8_t result_data[result_len];
  int32_t result = split_secret(threshold, share_count, secret_data, secret_len, result_data, NULL, fake_random);
  assert(result == share_count);

  for(int i = 0; i < share_count; i++) {
    size_t offset = i * secret_len;
    output_shares[i] = data_to_hex(result_data + offset, secret_len);
  }

  free(secret_data);

  return secret_len;
}

static char* _test_recover_secret(uint8_t threshold, const char** recovery_shares, const uint8_t* recovery_share_indexes) {
  uint8_t* shares[threshold];
  size_t share_len;
  for(int i = 0; i < threshold; i++) {
    share_len = hex_to_data(recovery_shares[i], &shares[i]);
  }

  uint8_t secret_data[share_len];

  int32_t result = recover_secret(threshold, recovery_share_indexes, (const uint8_t **)shares, share_len, secret_data);
  assert(result == share_len);

  for(int i = 0; i < threshold; i++) {
    free(shares[i]);
  }

  return data_to_hex(secret_data, share_len);
}

static void _test_shamir(const char* secret, uint8_t threshold, uint8_t share_count, const uint8_t* recovery_share_indexes) {
  // printf("secret: %s\n", secret);

  char* output_shares[share_count];
  size_t secret_len = _test_split_secret(secret, threshold, share_count, output_shares);

  // for(int i = 0; i < share_count; i++) {
  //   printf("%d: %s\n", i, output_shares[i]);
  // }

  char* recovery_shares[threshold];
  for(int i = 0; i < threshold; i++) {
    recovery_shares[i] = output_shares[recovery_share_indexes[i]];
  }

  char* out_secret = _test_recover_secret(threshold, (const char **)recovery_shares, recovery_share_indexes);
  // printf("out_secret: %s\n", out_secret);

  for(int i = 0; i < share_count; i++) {
    free(output_shares[i]);
  }

  assert(equal_strings(secret, out_secret));

  free(out_secret);
}

static void test_shamir() {
  _test_shamir("0ff784df000c4380a5ed683f7e6e3dcf", 3, 5, (uint8_t[]){1, 2, 4});
  _test_shamir("204188bfa6b440a1bdfd6753ff55a8241e07af5c5be943db917e3efabc184b1a", 2, 7, (uint8_t[]){3, 4});
}

// Regression: interpolate() must reject out-of-range n instead of
// overrunning its internal fixed-size scratch buffers (out-of-bounds
// stack read for n >= 18, write for n >= 25).
static void test_regression_interpolate_bounds() {
  uint8_t xi[26];
  uint8_t blocks[26][16];
  const uint8_t* y[26];
  for(int i = 0; i < 26; i++) { memset(blocks[i], i, 16); xi[i] = i; y[i] = blocks[i]; }
  uint8_t result[16];
  assert(interpolate(0, xi, 16, y, 0, result) == SHAMIR_ERROR_INTERPOLATION_FAILURE);
  assert(interpolate(17, xi, 16, y, 0, result) == SHAMIR_ERROR_INTERPOLATION_FAILURE);
  assert(interpolate(26, xi, 16, y, 0, result) == SHAMIR_ERROR_INTERPOLATION_FAILURE);
  // boundary: n == 16 still interpolates
  assert(interpolate(16, xi, 16, y, 0, result) == 16);
}

// Regression: interpolate() must reject a y length above 32 bytes
// instead of copying it into its 32-byte internal blocks (out-of-bounds
// stack write) and out of its 32-byte result buffer (out-of-bounds read).
static void test_regression_interpolate_length() {
  uint8_t xi[2] = {0, 1};
  uint8_t blocks[2][64];
  const uint8_t* y[2] = {blocks[0], blocks[1]};
  memset(blocks, 0x5a, sizeof(blocks));
  uint8_t result[64];
  assert(interpolate(2, xi, 33, y, 255, result) == SHAMIR_ERROR_INTERPOLATION_FAILURE);
  assert(interpolate(2, xi, 64, y, 255, result) == SHAMIR_ERROR_INTERPOLATION_FAILURE);
  // boundary: yl == 32 still interpolates
  assert(interpolate(2, xi, 32, y, 255, result) == 32);
}

int main() {
  test_hex();
  test_shamir();
  test_regression_interpolate_bounds();
  test_regression_interpolate_length();
}
