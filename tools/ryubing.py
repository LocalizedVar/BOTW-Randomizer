"""Makes the release zip for Ryubing: subsdk9 and main.npdm, the file that says what the program may do.

  python -I tools/ryubing.py <subsdk9> <the zip to make>

Ryubing lets the mod use the SD card only if main.npdm allows it. Without the card there is no menu. It must not go
into Eden: with it the game often stops while starting. Format: switchbrew.org, "NPDM".

Ours replaces the game's, so it grants what the game needs (values read from the files of 1.9.0;
apm:p and tspm are 1.0.0's) and on top the two system calls that map a process's memory a second time.
"""
import struct
import sys
import zipfile

NAME = b'BOTW Randomizer'                 # 15 characters fit
TITLE = 0x01007EF00011E000
# 64 bit, 36-bit addresses, bit 5: no device address space merge. The game's own has 39-bit addresses from
# 1.6.0 on; 1.0.0's loader looks for modules below 0x80000000 only, and all versions run with 36.
META_FLAGS = 0x23
THREAD_PRIORITY, CORE, STACK = 44, 0, 0x100000
FILE_ACCESS = 0xFFFFFFFFFFFFFFFF          # everything; the game's own 0x4000000000000000 isn't enough for the SD card in Ryubing
SERVICES = '''acc:u0 aoc:u apm apm:p appletOE audin:u audout:u audren:u banana bcat:u bsd:u bsdcfg caps:su caps:u csrng ectx:aw
friend:u fsp-srv hid htc htc:tenv htcs hwopus irs ldn:u ldr:ro lm mii:u mm:u mnpp:app nfc:mf:u nfc:user nfp:user ngc:u ngct:u
nifm:u nim:eca notif:a nsd:u ntc nvdrv pcm pctl pl:u prepo:u set sfdnsres ssl time:u tspm vi:u'''.split()
GAME_SYSTEM_CALLS = [*range(0x01, 0x2A), 0x2C, 0x2D, 0x2F, *range(0x32, 0x37), 0x5F]
OUR_SYSTEM_CALLS = (0x74, 0x75)           # map and unmap process memory: hooks


def system_calls(wanted):
    """One word per 24 calls: 0b01111 below the mask, the group's number in the top 3 bits."""
    words = {}
    for n in wanted:
        words[n // 24] = words.get(n // 24, 0) | 1 << (n % 24)
    return [group << 29 | mask << 5 | 0xF for group, mask in sorted(words.items())]


def kernel_access():
    # threads (priorities, cores), then: application, kernel version, 512 handles, debugging as the game has it
    calls = system_calls({*GAME_SYSTEM_CALLS, *OUR_SYSTEM_CALLS})
    return struct.pack(f'<{len(calls) + 5}I', 0x020073B7, *calls, 0x00005FFF, 0x0048BFFF, 0x02007FFF, 0x0002FFFF)


def services():
    return b''.join(bytes([len(s) - 1]) + s.encode() for s in SERVICES)


def aligned(b):
    return b + bytes(-len(b) % 16)


def make():
    svc, kernel = services(), kernel_access()
    # ACID: the most the program may ever ask for
    rights = struct.pack('<B3xQ4Q', 1, FILE_ACCESS, 0, 0, 0, 0)
    parts, at, table = b'', 0x240, []
    for p in (rights, svc, kernel):
        table += [at + len(parts), len(p)]
        parts += aligned(p)
    size = 0x240 + len(parts) - 0x100
    acid = bytes(0x200) + struct.pack('<4sI4xIQQ', b'ACID', size, 3, 0x0100000000010000, 0x01FFFFFFFFFFFFFF) + struct.pack('<6I8x', *table) + parts
    # ACI0: what it asks for
    asks = struct.pack('<B3xQ4I', 1, FILE_ACCESS, 0x1C, 0, 0x1C, 0)
    parts, at, table = b'', 0x40, []
    for p in (asks, svc, kernel):
        table += [at + len(parts), len(p)]
        parts += aligned(p)
    aci = struct.pack('<4s12xQ8x', b'ACI0', TITLE) + struct.pack('<6I8x', *table) + parts
    acid, acid_at = aligned(acid), 0x80
    meta = struct.pack('<4s8xBxBB8xII', b'META', META_FLAGS, THREAD_PRIORITY, CORE, 0, STACK) + NAME.ljust(16, b'\0')
    meta = meta.ljust(0x70, b'\0') + struct.pack('<4I', acid_at + len(acid), len(aci), acid_at, len(acid))
    return meta + acid + aci


def main():
    subsdk9, path = sys.argv[1:]
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        z.write(subsdk9, 'BOTW Randomizer/exefs/subsdk9')
        z.writestr('BOTW Randomizer/exefs/main.npdm', make(), zipfile.ZIP_DEFLATED)


if __name__ == '__main__':
    main()
