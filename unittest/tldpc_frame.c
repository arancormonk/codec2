/*---------------------------------------------------------------------------*\

  FILE........: tldpc_frame.c

  Checks that ldpc_decode_frame() writes exactly ldpc_decode_frame_size()
  bytes, and returns the transmitted data bits, for the LDPC code of every
  OFDM mode: full length codes, shortened codes (e.g. 2020, datac4), and
  unequal protection with a payload longer than the codeword (2020B).

\*---------------------------------------------------------------------------*/

/*
  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU Lesser General Public License version 2.1, as
  published by the Free Software Foundation.  This program is
  distributed in the hope that it will be useful, but WITHOUT ANY
  WARRANTY; without even the implied warranty of MERCHANTABILITY or
  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
  License for more details.

  You should have received a copy of the GNU Lesser General Public License
  along with this program; if not, see <http://www.gnu.org/licenses/>.
*/

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codec2_ofdm.h"
#include "interldpc.h"
#include "ldpc_codes.h"
#include "ofdm_internal.h"

#define GUARD 1024   /* larger than any mismatch between the frame sizes */
#define UNWRITTEN 85 /* the decoder writes only 0 and 1 */

static int run(char *mode) {
  struct OFDM_CONFIG config;
  ofdm_init_mode(mode, &config);
  struct OFDM *ofdm = ofdm_create(&config);
  struct LDPC ldpc;
  ldpc_codes_setup(&ldpc, ofdm->codename);
  ldpc_mode_specific_setup(ofdm, &ldpc);

  int ndata = ldpc.data_bits_per_frame, ncoded = ldpc.coded_bits_per_frame;
  int size = ldpc_decode_frame_size(&ldpc);
  uint8_t *tx_bits = malloc(ndata);
  int *codeword = malloc(sizeof(int) * ncoded);
  float *llr = malloc(sizeof(float) * ncoded);
  uint8_t *rx_bits = malloc(size + GUARD);

  for (int i = 0; i < ndata; i++) tx_bits[i] = rand() & 1;
  ldpc_encode_frame(&ldpc, codeword, tx_bits);
  for (int i = 0; i < ncoded; i++) llr[i] = codeword[i] ? -10.0 : 10.0;

  memset(rx_bits, UNWRITTEN, size + GUARD);
  int iter = 0, parity_checks = 0;
  ldpc_decode_frame(&ldpc, &parity_checks, &iter, rx_bits, llr);

  int written = size + GUARD;
  while (written > 0 && rx_bits[written - 1] == UNWRITTEN) written--;
  int pass = (written == size) && (memcmp(tx_bits, rx_bits, ndata) == 0) &&
             (parity_checks == ldpc.NumberParityBits);
  printf("%-8s data: %4d coded: %4d codeword: %4d size: %4d written: %4d %s\n",
         mode, ndata, ncoded, ldpc.ldpc_coded_bits_per_frame, size, written,
         pass ? "PASS" : "FAIL");

  free(tx_bits);
  free(codeword);
  free(llr);
  free(rx_bits);
  ofdm_destroy(ofdm);
  return pass;
}

int main(void) {
  char *modes[] = {"700D",   "700E",   "2020",   "2020B",   "datac0",
                   "datac1", "datac3", "datac4", "datac13", "datac14"};
  int pass = 1;
  for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++)
    pass &= run(modes[i]);
  return pass ? 0 : 1;
}
