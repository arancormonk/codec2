/*---------------------------------------------------------------------------*\

  FILE........: tldpc_frame.c

  Checks that ldpc_decode_frame() writes exactly ldpc_decode_frame_size()
  bytes, and returns the transmitted data bits, for the LDPC code of every
  OFDM mode: full length codes, shortened codes (e.g. 2020, datac4), and
  unequal protection with a payload longer than the codeword (2020B).  Also
  checks that a custom configuration that does not fit its code is refused.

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
#include "freedv_api.h"
#include "interldpc.h"
#include "ldpc_codes.h"
#include "ofdm_internal.h"

#define GUARD 1024   /* larger than any mismatch between the frame sizes */
#define UNWRITTEN 85 /* the decoder writes only 0 and 1 */

static int run_config(char *mode, struct OFDM_CONFIG *config) {
  struct OFDM *ofdm = ofdm_create(config);
  struct LDPC ldpc;
  ldpc_codes_setup(&ldpc, ofdm->codename);
  if (!ldpc_mode_specific_setup(ofdm, &ldpc)) {
    printf("%-8s refused FAIL\n", mode);
    ofdm_destroy(ofdm);
    return 0;
  }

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

static int run(char *mode) {
  struct OFDM_CONFIG config;
  ofdm_init_mode(mode, &config);
  return run_config(mode, &config);
}

/* 2020B with a codeword longer than the transmitted packet */
static int run_2020B_long_code(void) {
  struct OFDM_CONFIG config;
  ofdm_init_mode("2020B", &config);
  config.nc = 35;
  config.txtbits = 0;
  config.codename = "HRAb_396_504";
  return run_config("2020B504", &config);
}

#if FREEDV_MODE_DATA_CUSTOM_EN
/* opens a raw data mode with nc carriers in place of the number in mode */
static int custom(char *mode, int nc, int expect_open) {
  struct OFDM_CONFIG config;
  ofdm_init_mode(mode, &config);
  if (nc) config.nc = nc;
  struct freedv_advanced adv;
  memset(&adv, 0, sizeof(adv));
  adv.config = &config;
  struct freedv *f = freedv_open_advanced(FREEDV_MODE_DATA_CUSTOM, &adv);
  int pass = (f != NULL) == expect_open;
  printf("custom %-8s nc: %2d %s %s\n", mode, config.nc,
         f ? "opened" : "refused", pass ? "PASS" : "FAIL");
  if (f) freedv_close(f);
  return pass;
}
#endif

int main(void) {
  char *modes[] = {"700D",   "700E",   "2020",   "2020B",   "datac0",
                   "datac1", "datac3", "datac4", "datac13", "datac14"};
  int pass = 1;
  for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++)
    pass &= run(modes[i]);
  pass &= run_2020B_long_code();
#if FREEDV_MODE_DATA_CUSTOM_EN
  pass &= custom("datac14", 0, 1);
  pass &= custom("2020B", 0, 1);
  pass &= custom("2020B", 23, 0);   /* protected bits beyond the payload */
  pass &= custom("datac14", 12, 0); /* more payload than the code holds */
#endif
  return pass ? 0 : 1;
}
