//              ---- keyboard.h ----
// this source code (making up part of the keyboard driver)
// is copyright 2007 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#ifndef keyboard_h
#define keyboard_h

// Wait for a key to be pressed, and return its char. 0: it can't wait for one
unsigned char input_get_key(void);

#endif
