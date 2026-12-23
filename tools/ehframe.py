"""Function start addresses from the MOD0 eh_frame_hdr binary-search table."""
import struct


def function_starts(img):
    mod0 = struct.unpack_from('<I', img, 4)[0]
    hdr = mod0 + struct.unpack_from('<i', img, mod0 + 0x10)[0]
    ver, ptr_enc, cnt_enc, tbl_enc = img[hdr:hdr + 4]
    assert ver == 1 and tbl_enc == 0x3B and cnt_enc == 0x03, (ver, ptr_enc, cnt_enc, tbl_enc)
    p = hdr + 4 + 4                        # skip eh_frame_ptr (sdata4/pcrel)
    count = struct.unpack_from('<I', img, p)[0]; p += 4
    starts = []
    for i in range(count):
        loc, _fde = struct.unpack_from('<ii', img, p + i * 8)
        starts.append(hdr + loc)           # datarel = relative to hdr start
    return starts
