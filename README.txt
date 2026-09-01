MegaEmu Z80 continuation patch

Implemented/validated in this revision:
- I/O callback interface for IN/OUT.
- ED IN r,(C) and OUT (C),r using full BC port address.
- Immediate IN A,(n) / OUT (n),A through I/O callbacks.
- INI/IND/INIR/INDR and OUTI/OUTD/OTIR/OTDR transfer paths and repeat timing.
- R refresh increments for CB/ED/DD/FD/DDCB/FDCB opcode fetches.
- Repeated DD/FD prefix timing (last prefix wins + 4T per extra prefix).
- Conditional CALL/RET cycle prediction fixed for untaken branches.
- Existing IX/IY, DDCB/FDCB, ED, NMI, BUSREQ fixes retained.

Standalone validation in this archive:
ALU_EXHAUSTIVE_OK
ED_BASIC_OK
INDEXED_OK
NMI_BUS_OK
IO_BLOCK_OK
PREFIX_REFRESH_OK
PRIMARY_256_SMOKE_OK 256
100000_INSTRUCTIONS_OK

Note: the supplied archive still lacks the full MegaEmu integration headers (for example megadrive.h), so a full application build cannot be claimed from this package alone.
