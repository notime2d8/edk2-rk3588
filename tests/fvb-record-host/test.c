// SPDX-License-Identifier: BSD-2-Clause-Patent
//
// Restarts at every step of keeping a change (RkFvbRtChanged in RkFvbRt.c) and
// takes the record as the next start does: a kept change is whole, a cut one is
// not taken, and a card with another store is left alone.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint64_t UINT64;
typedef uint32_t UINT32;
typedef uintptr_t UINTN;
typedef char CHAR8;
typedef void VOID;
#define STATIC static
#define IN
#define OUT
#define CONST const
#define SIZE_4KB 4096
#define SIGNATURE_64(a,b,c,d,e,f,g,h) \
  ((UINT64)(a) | (UINT64)(b) << 8 | (UINT64)(c) << 16 | (UINT64)(d) << 24 | \
   (UINT64)(e) << 32 | (UINT64)(f) << 40 | (UINT64)(g) << 48 | (UINT64)(h) << 56)
#include "../../edk2-rockchip/Silicon/Rockchip/Drivers/RkFvbDxe/FvbRecord.h"

#define STORE (16 * 1024)

static _Alignas (8) uint8_t Ram[FVB_RECORD_DATA_OFFSET + STORE];   // survives the restart
static uint8_t Card[STORE], Memory[STORE];
static int     Left;      // steps until the restart, -1: none

static UINT32 Crc (VOID *Data, UINTN Size)
{
  uint8_t *P = Data; UINT32 C = ~0u;
  while (Size--) { C ^= *P++; for (int K = 0; K < 8; K++) C = (C >> 1) ^ (0xEDB88320u & -(C & 1)); }
  return ~C;
}

static int Step (void) { if (Left == 0) return 0; if (Left > 0) Left--; return 1; }

// as RkFvbRtChanged, one step per 1 KB of data
static int Changed (UINT32 BaseCrc)
{
  FVB_RECORD_HEADER Header;
  if (!Step ()) return 0;
  ((FVB_RECORD_HEADER *)Ram)->Signature = 0;
  for (int At = 0; At < STORE; At += 1024) {
    if (!Step ()) return 0;
    memcpy (Ram + FVB_RECORD_DATA_OFFSET + At, Memory + At, 1024);
  }
  FvbRecordSeal (&Header, STORE, BaseCrc, Crc (Ram + FVB_RECORD_DATA_OFFSET, STORE), Crc);
  if (!Step ()) return 0;
  memcpy (Ram, &Header, sizeof (Header));
  return 1;
}

static const char *Take (void)
{
  return FvbRecordCheck ((FVB_RECORD_HEADER *)Ram, STORE, Crc (Card, STORE), Ram + FVB_RECORD_DATA_OFFSET, Crc);
}

static void Fill (uint8_t *P) { for (int I = 0; I < STORE; I++) P[I] = (uint8_t)rand (); }

#define EXPECT(what, cond) do { Cases++; if (!(cond)) { printf ("FAIL %s (line %d)\n", what, __LINE__); Failed++; } } while (0)

int main (void)
{
  int Cases = 0, Failed = 0;
  uint8_t First[STORE];
  srand (1);
  Fill (Ram); Fill (Card);
  EXPECT ("noise after a power cut", Take () != NULL);
  for (int Cut = -1; Cut < 20; Cut++) {
    Fill (Card); memcpy (Memory, Card, STORE); memset (Ram, 0, sizeof (Ram));
    Memory[100] ^= 1; Left = -1; Changed (Crc (Card, STORE)); memcpy (First, Memory, STORE);
    EXPECT ("a whole change", Take () == NULL && !memcmp (Ram + FVB_RECORD_DATA_OFFSET, First, STORE));
    Memory[9000] ^= 4; Left = Cut;
    int Done = Changed (Crc (Card, STORE));
    const char *Why = Take ();
    if (Done) EXPECT ("a second one", Why == NULL && !memcmp (Ram + FVB_RECORD_DATA_OFFSET, Memory, STORE));
    else if (Cut == 0) EXPECT ("cut before it began", Why == NULL && !memcmp (Ram + FVB_RECORD_DATA_OFFSET, First, STORE));
    else EXPECT ("cut in the middle", Why != NULL);
  }
  Left = -1; Changed (Crc (Card, STORE));
  EXPECT ("before the card changes", Take () == NULL);
  Card[5] ^= 1;
  EXPECT ("another store on the card", Take () != NULL);
  Card[5] ^= 1;
  for (int I = 0; I < 2000; I++) {
    size_t At = (size_t)rand () % (sizeof (FVB_RECORD_HEADER) + STORE);
    if (At >= sizeof (FVB_RECORD_HEADER)) At += FVB_RECORD_DATA_OFFSET - sizeof (FVB_RECORD_HEADER);
    Ram[At] ^= (uint8_t)(1 << (rand () & 7));
    EXPECT ("one bit fell over", Take () != NULL);
    Left = -1; Changed (Crc (Card, STORE));
  }
  printf ("%d cases, %d failed\n", Cases, Failed);
  return Failed != 0;
}
