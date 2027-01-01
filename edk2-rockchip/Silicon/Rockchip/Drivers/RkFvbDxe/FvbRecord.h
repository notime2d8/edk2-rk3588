/** @file
  Variable changes an OS makes on an SD card, kept in DRAM over a restart.

  After ExitBootServices the card belongs to the OS, and TF-A has no driver
  for it. Every change therefore copies the store to DRAM that a restart
  leaves alone. The next start takes that copy, if the card still has the
  store the changes were made to, and writes it to the card. A power cut
  loses it, and then the store on the card stays as it is.

  The decisions only, for the driver and for tests/fvb-record-host.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef FVB_RECORD_H_
#define FVB_RECORD_H_

#define FVB_RECORD_SIGNATURE    SIGNATURE_64 ('R', 'K', 'F', 'V', 'B', 'R', 'C', '1')
#define FVB_RECORD_DATA_OFFSET  SIZE_4KB

typedef struct {
  UINT64    Signature;
  UINT32    HeaderSize;
  UINT32    DataSize;
  UINT32    BaseCrc;     // CRC32 of the store on the card that was changed
  UINT32    DataCrc;
  UINT32    Reserved;    // 0
  UINT32    HeaderCrc;   // CRC32 of this header up to here
} FVB_RECORD_HEADER;

typedef UINT32 (*FVB_RECORD_CRC)(
  VOID   *Data,
  UINTN  Size
  );

STATIC
inline
VOID
FvbRecordSeal (
  OUT FVB_RECORD_HEADER  *Header,
  IN  UINT32             DataSize,
  IN  UINT32             BaseCrc,
  IN  UINT32             DataCrc,
  IN  FVB_RECORD_CRC     Crc
  )
{
  Header->Signature  = FVB_RECORD_SIGNATURE;
  Header->HeaderSize = sizeof (*Header);
  Header->DataSize   = DataSize;
  Header->BaseCrc    = BaseCrc;
  Header->DataCrc    = DataCrc;
  Header->Reserved   = 0;
  Header->HeaderCrc  = Crc (Header, sizeof (*Header) - sizeof (UINT32));
}

/**
  NULL if the record applies to a store with this CRC32, else why it does not.
**/
STATIC
inline
CONST CHAR8 *
FvbRecordCheck (
  IN FVB_RECORD_HEADER  *Header,
  IN UINT32             DataSize,
  IN UINT32             BaseCrc,
  IN VOID               *Data,
  IN FVB_RECORD_CRC     Crc
  )
{
  if (Header->Signature != FVB_RECORD_SIGNATURE) {
    return "none";
  }

  if (  (Header->HeaderSize != sizeof (*Header))
     || (Header->DataSize != DataSize)
     || (Header->HeaderCrc != Crc (Header, sizeof (*Header) - sizeof (UINT32)))
     || (Header->DataCrc != Crc (Data, DataSize)))
  {
    return "damaged";
  }

  return (Header->BaseCrc == BaseCrc) ? NULL : "made on another store";
}

#endif
