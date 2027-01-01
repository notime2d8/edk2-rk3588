/* The checks of HiddenRamDxe on the host: the driver's own file, over RAM
 * mapped at the RK3588's addresses. A page shared between two of them is an
 * alias; a bad cell is a write that is lost.
 *
 * SPDX-License-Identifier: BSD-2-Clause-Patent */
#define _GNU_SOURCE
#include "../../edk2-rockchip/Silicon/Rockchip/RK3588/Drivers/HiddenRamDxe/HiddenRamDxe.c"

int   printf (const char *, ...);
void  *mmap (void *, unsigned long, int, int, int, long);
int   munmap (void *, unsigned long);
int   memfd_create (const char *, unsigned);
int   ftruncate (int, long);
void  exit (int);

#define HIDDEN  0x1F0000000ULL

static int             fails;
static UINT64          top = SIZE_4GB;
static RKATAG_DDR_MEM  tag, *tagp = &tag;
static UINT64          stuck;       /* a word that does not take what is written */
static int             mapped, gcd, exec_map, nvar;   /* gcd: 0 none, 1 reserved, 2 RAM */
static int             fail_map, fail_add;

#define CHECK(c)  do { if (!(c)) { fails++; printf ("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

EFI_GUID gRockchipTokenSpaceGuid, gEfiCpuArchProtocolGuid, gEfiEndOfDxeEventGroupGuid, gEfiEventAfterReadyToBootGuid;

static EFI_STATUS EFIAPI SetAttr (EFI_CPU_ARCH_PROTOCOL *t, EFI_PHYSICAL_ADDRESS b, UINT64 l, UINT64 a)
{
  CHECK (b == HIDDEN && l == HOLE_SIZE);
  if (fail_map) return EFI_UNSUPPORTED;
  mapped = !(a & EFI_MEMORY_RP);
  return EFI_SUCCESS;
}
static EFI_CPU_ARCH_PROTOCOL cpu = { .SetMemoryAttributes = SetAttr };
static EFI_STATUS EFIAPI Locate (EFI_GUID *g, VOID *r, VOID **i) { *i = &cpu; return EFI_SUCCESS; }
static EFI_TPL tpl = TPL_APPLICATION;
static EFI_TPL EFIAPI Raise (EFI_TPL n) { EFI_TPL o = tpl; tpl = n; return o; }
static VOID EFIAPI Restore (EFI_TPL o) { tpl = o; }
static EFI_STATUS EFIAPI Add (EFI_GCD_MEMORY_TYPE t, EFI_PHYSICAL_ADDRESS b, UINT64 l, UINT64 c)
{
  CHECK (gcd == 0 && b == HIDDEN && l == HOLE_SIZE);
  CHECK (t != EfiGcdMemoryTypeSystemMemory || c == RAM_CAPABILITIES);
  if (t == EfiGcdMemoryTypeSystemMemory && fail_add) return EFI_OUT_OF_RESOURCES;
  gcd = t == EfiGcdMemoryTypeSystemMemory ? 2 : 1;
  return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI Remove (EFI_PHYSICAL_ADDRESS b, UINT64 l) { CHECK (gcd == 1); gcd = 0; return EFI_SUCCESS; }
static EFI_STATUS EFIAPI GcdAttr (EFI_PHYSICAL_ADDRESS b, UINT64 l, UINT64 a) { CHECK (gcd == 2 && a == EFI_MEMORY_WB); exec_map = 1; return EFI_SUCCESS; }
static UINT8  try;            /* RamTry; 0: not there */
static int    saves, save_works, clear_fails, freed, free_fails, tos, events;
static EFI_EVENT_NOTIFY  notify[2];
static EFI_STATUS EFIAPI GetVar (CHAR16 *n, EFI_GUID *g, UINT32 *a, UINTN *s, VOID *d)
{
  if (!try) return EFI_NOT_FOUND;
  *(UINT8 *)d = try; *s = 1;
  return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI SetVar (CHAR16 *n, EFI_GUID *g, UINT32 a, UINTN s, VOID *d)
{
  if (n[0] == 'R') {
    CHECK (s == 0 && a == TRY_ATTRIBUTES && gcd == 0 && !mapped && !freed);
    if (clear_fails) return EFI_DEVICE_ERROR;
    try = 0;
    return EFI_SUCCESS;
  }
  CHECK (s == sizeof (HIDDEN_RAM_REPORT) && !(a & EFI_VARIABLE_NON_VOLATILE));
  nvar++;
  return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI Free (EFI_PHYSICAL_ADDRESS b, UINTN n)
{
  CHECK (b == 0x8400000 && n == 0x1000);
  if (free_fails) return EFI_NOT_FOUND;
  freed++;
  return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI NewEvent (UINT32 t, EFI_TPL l, EFI_EVENT_NOTIFY f, CONST VOID *c, CONST EFI_GUID *g, EFI_EVENT *e)
{
  CHECK (l == TPL_CALLBACK && events < 2);
  CHECK (g == (events ? &gEfiEventAfterReadyToBootGuid : &gEfiEndOfDxeEventGroupGuid));
  notify[events++] = f;
  return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI Close (EFI_EVENT e) { return EFI_SUCCESS; }
VOID ArmCallSmc (ARM_SMC_ARGS *a) { CHECK (a->Arg0 == 0xBF00FF01); a->Arg0 = tos ? 0x384fb3e0 : MAX_UINT64; }
static EFI_SYSTEM_TABLE  st;
EFI_SYSTEM_TABLE         *gST = &st;
static EFI_BOOT_SERVICES    bs = { .FreePages = Free, .CreateEventEx = NewEvent, .CloseEvent = Close, .LocateProtocol = Locate, .RaiseTPL = Raise, .RestoreTPL = Restore };
static EFI_DXE_SERVICES     ds = { .AddMemorySpace = Add, .RemoveMemorySpace = Remove, .SetMemorySpaceAttributes = GcdAttr };
static EFI_RUNTIME_SERVICES rs = { .GetVariable = GetVar, .SetVariable = SetVar };
EFI_BOOT_SERVICES    *gBS = &bs;
EFI_DXE_SERVICES     *gDS = &ds;
EFI_RUNTIME_SERVICES *gRT = &rs;

VOID *EFIAPI CopyMem (VOID *d, CONST VOID *s, UINTN n) { return __builtin_memcpy (d, s, n); }
VOID *EFIAPI ZeroMem (VOID *d, UINTN n) { return __builtin_memset (d, 0, n); }
VOID *EFIAPI WriteBackInvalidateDataCacheRange (VOID *a, UINTN n)
{
  if (stuck >= (UINT64)a && stuck < (UINT64)a + n) *(UINT64 *)stuck = 0x55;
  return a;
}
UINT64 EFIAPI GetPerformanceCounter (VOID) { static UINT64 t; return t += 1000; }
UINT64 EFIAPI GetTimeInNanoSecond (UINT64 t) { return t; }
UINT64 EFIAPI SdramGetMemorySize (VOID) { return top; }
RKATAG_DDR_MEM *RkAtagsGetDdrMem (VOID) { return tagp; }
UINT32 test_saves (VOID) { return saves; }
BOOLEAN EFIAPI DebugPrintEnabled (VOID) { return FALSE; }
BOOLEAN EFIAPI DebugPrintLevelEnabled (CONST UINTN l) { return FALSE; }
VOID EFIAPI DebugPrint (UINTN l, CONST CHAR8 *f, ...) { }

/* RAM at 0x400000 - 0xF0000000 and the hidden bank; alias: the bank is the
 * block at that address instead of its own. */
static void world (UINT64 alias)
{
  int  low = memfd_create ("low", 0), hid = memfd_create ("hid", 0);

  if (ftruncate (low, SIZE_4GB) || ftruncate (hid, HOLE_SIZE)) exit (2);
  munmap ((void *)SIZE_4MB, HOLE_BASE - SIZE_4MB);
  munmap ((void *)HIDDEN, HOLE_SIZE);
  if (mmap ((void *)SIZE_4MB, HOLE_BASE - SIZE_4MB, 3, 0x11, low, SIZE_4MB) != (void *)SIZE_4MB) { printf ("mmap low\n"); exit (2); }
  if (mmap ((void *)HIDDEN, HOLE_SIZE, 3, 0x11, alias ? low : hid, alias) != (void *)HIDDEN) { printf ("mmap high\n"); exit (2); }
  __asm__ volatile ("" ::: "memory");
  __builtin_memset (&mReport, 0, sizeof (mReport));
  __builtin_memset (&tag, 0, sizeof (tag));
  tagp = &tag;
  tag.Count = 2;
  tag.Bank[0] = 0;      tag.Bank[1] = HIDDEN;
  tag.Bank[2] = HOLE_BASE; tag.Bank[3] = HOLE_SIZE;
  top = SIZE_4GB; stuck = 0; mapped = gcd = exec_map = nvar = fail_map = fail_add = 0;
  try = TRY_HIDDEN; save_works = 1; saves = 3; mSaves = clear_fails = freed = free_fails = tos = events = 0;
}

static void start (void)
{
  events = 0;
  HiddenRamInitialize (NULL, NULL);
  CHECK (events == 1 && nvar == 0);
  notify[0] (NULL, NULL);                    /* EndOfDxe */
  saves += save_works;                       /* ReadyToBoot: RkFvbDxe */
  CHECK (gcd == 0 && !mapped && !freed);     /* nothing before that */
  if (events > 1) notify[1] (NULL, NULL);
  CHECK (tpl == TPL_APPLICATION);
}
static UINT32 go (void) { start (); CHECK (nvar == 1 && !try); return mReport.Result; }

int main (void)
{
  UINT64  *w;

  world (0);
  w = (UINT64 *)(HIDDEN + PROBE_START); *w = 0x1234;
  CHECK (go () == HiddenRamAdded && gcd == 2 && exec_map && *w == 0 && mReport.TestMicroSeconds);

  /* the other address of RAM in use: that RAM is as it was, and it is not added */
  for (UINT64 b = HOLE_SIZE; b < HOLE_BASE; b += 5 * (UINT64)HOLE_SIZE) {
    world (b);
    w = (UINT64 *)(b + PROBE_START); *w = 0xDEADBEEF; w[1] = 77;
    CHECK (go () == HiddenRamAlias && gcd == 0 && !mapped && *w == 0xDEADBEEF && w[1] == 77 && mReport.Address == b + PROBE_START);
  }

  world (0); stuck = HIDDEN + 0xABCDE8;
  CHECK (go () == HiddenRamBadData && gcd == 0 && !mapped && mReport.Address == stuck && mReport.Found == 0x55);

  world (0); tagp = NULL;             CHECK (go () == HiddenRamNoTag && gcd == 0 && !mapped);
  world (0); tag.Count = 1; tag.Bank[1] = HOLE_BASE;
                                      CHECK (go () == HiddenRamNoBank && gcd == 0 && !mapped);
  world (0); tag.Count = 11;          CHECK (go () == HiddenRamNoBank && gcd == 0);
  world (0); tag.Count = 0;           CHECK (go () == HiddenRamNoBank && gcd == 0);
  world (0); tag.Bank[3] = SIZE_1GB;  CHECK (go () == HiddenRamNoBank && gcd == 0);
  world (0); tag.Bank[1] = 0x100000000ULL; CHECK (go () == HiddenRamNoBank && gcd == 0);
  world (0); top = 0x200000000ULL;    CHECK (go () == HiddenRamNoBank && gcd == 0);   /* inside the RAM already known */
  world (0); fail_map = 1;            CHECK (go () == HiddenRamMapFailed);
  world (0); fail_add = 1;            CHECK (go () == HiddenRamAddFailed && gcd == 0);

  /* the 16 MB at every start, the 256 MB only when asked for */
  world (0); try = 0;                 CHECK (go () == HiddenRamNotAsked && mReport.OpteeResult == OpteeRamFreed && freed == 1 && gcd == 0);
  world (0); try = 0; save_works = 0; CHECK (go () == HiddenRamNotAsked && freed == 1);   /* nothing to save, most starts */
  world (0); try = 1;                 CHECK (go () == HiddenRamNotAsked && freed == 1 && gcd == 0);
  world (0); try = 3;                 CHECK (go () == HiddenRamAdded && freed == 1 && gcd == 2);
  world (0); try = 0; tos = 1;        CHECK (go () == HiddenRamNotAsked && mReport.OpteeResult == OpteeRamInUse && !freed);
  world (0); try = 0; free_fails = 1; go (); CHECK (mReport.OpteeResult == OpteeRamFailed && mReport.OpteeStatus == EFI_NOT_FOUND);
  /* the store did not reach the disk, or the variable stayed: no 256 MB */
  world (0); try = 2; save_works = 0; CHECK (go () == HiddenRamNotSaved && freed == 1 && gcd == 0 && !mapped);
  world (0); clear_fails = 1; start (); CHECK (events == 2 && freed == 1 && gcd == 0 && nvar == 1 && mReport.Result == HiddenRamNotAsked);
  /* the start after one that hung */
  world (0); HiddenRamInitialize (NULL, NULL); notify[0] (NULL, NULL); mReport.Asked = 0; start (); CHECK (events == 2 && freed == 1 && gcd == 0);

  printf ("hidden-ram: %s\n", fails ? "FAILED" : "all passed");
  return fails != 0;
}
