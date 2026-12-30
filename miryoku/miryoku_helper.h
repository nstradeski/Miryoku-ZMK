// Key helper: search the keymap on the left half's screen
// (modules/miryoku-strata, see its README). Only for keyboards that build the
// miryoku-strata module: their keymap defines MIRYOKU_HELPER first.
//
// Both TOP outer pinky keys together (within 50 ms) turn the helper on, and
// again turn it off. While it is on, the HELPER layer is on top and every key
// goes to the screen instead of the computer:
//
//   letters, space    type the search ("hash", "tab", "volume")
//   Bksp              delete a letter
//   Up / Down         pick a match, or scroll the description
//   Enter             open the match (Enter / Bksp / Esc go back)
//   Esc               clear the search; with it empty, leave the helper
//
//        outer   Q W E R T  |  Y U I O P   outer
//   top  Esc     letters    |  letters     Up
//   home Esc     letters    |  letters  '  Down
//   bot  Esc     letters    |  letters     Enter
//   thumbs  Esc  Space  Up  |  Enter  Bksp  Down
//
// The keys are where the thumbs and fingers already expect them: Esc on the
// Esc thumb, Enter and Bksp on theirs, Up / Down on the two remaining thumbs
// (Tab and Del) and the right outer pinky column.

#pragma once

#if defined (MIRYOKU_HELPER)

#define MIRYOKU_LAYERMAPPING_HELPER(...) __VA_ARGS__
#define MIRYOKU_LAYER_HELPER \
&hlp HLP_ESC  &hlp HLP_Q  &hlp HLP_W  &hlp HLP_E  &hlp HLP_R  &hlp HLP_T      &hlp HLP_Y  &hlp HLP_U  &hlp HLP_I     &hlp HLP_O    &hlp HLP_P     &hlp HLP_UP \
&hlp HLP_ESC  &hlp HLP_A  &hlp HLP_S  &hlp HLP_D  &hlp HLP_F  &hlp HLP_G      &hlp HLP_H  &hlp HLP_J  &hlp HLP_K     &hlp HLP_L    &hlp HLP_SQT   &hlp HLP_DOWN \
&hlp HLP_ESC  &hlp HLP_Z  &hlp HLP_X  &hlp HLP_C  &hlp HLP_V  &hlp HLP_B      &hlp HLP_N  &hlp HLP_M  &hlp HLP_COMMA &hlp HLP_DOT  &hlp HLP_SLASH &hlp HLP_ENTER \
&hlp HLP_ESC  &hlp HLP_SPACE  &hlp HLP_UP                                      &hlp HLP_ENTER  &hlp HLP_BKSP  &hlp HLP_DOWN

// Top outer pinky keys (row by row: 12 top, 12 home, 12 bottom, 6 thumbs).
#define U_HELPER_COMBO_KEYS 0 11

#endif
