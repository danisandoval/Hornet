"""Makes a second pinned save image for the oracle from one a run wrote back (local/oracle/<run>/saveram.bin).

  py -I tools/oracle/make_save_variant.py badheader <in saveram.bin> <out .bin> [--name DAYTONA]
  py -I tools/oracle/make_save_variant.py full local/oracle/saveram/baseline.bin local/oracle/saveram/full.bin

full: both memories taken by one save FILLER each, so the boot's check finds no room (result 4).

badheader: the first data byte of the game's save on the internal memory is changed, so the save's 16-byte header
text no longer matches (0x0601e958: result 8, "unreadable"): the boot shows the message screen 0x0601f9cc.

Image layout (as src/game/lib_bup.cpp reads it): the internal memory's 32 KB (64-byte blocks), the cartridge's
512 KB, 12 bytes of other state. A save's first block starts with 0x80000000; each block's first 4 bytes are a
mark and the rest carries one stream: name (11), language (1), comment (10), date (4), data size (4), the numbers of
the save's other blocks (2 bytes each, ending with 0), then the data. The output is written once and never changed
afterwards (the baseline rule); run_trace.ps1 -SaveRam picks it.
"""
import argparse
import sys

INTERNAL, BLOCK = 0x8000, 64


def find_save(img, name):
    for b in range(2, INTERNAL // BLOCK):
        at = b * BLOCK
        if img[at:at + 4] == b"\x80\x00\x00\x00" and img[at + 4:at + 4 + len(name)] == name.encode():
            return b
    return None


def stream_offsets(img, first):
    """The image offsets of the save's stream bytes, in order (first block, then its listed blocks)."""
    def block_bytes(b):
        return list(range(b * BLOCK + 4, (b + 1) * BLOCK))

    offs = block_bytes(first)
    blocks, used, i = [], 0, 30  # i: after name (11), language (1), comment (10), date (4), data size (4)
    while True:
        if i + 2 > len(offs):  # the list runs on into the save's next block (already listed by then)
            offs += block_bytes(blocks[used])
            used += 1
        n = img[offs[i]] << 8 | img[offs[i + 1]]
        i += 2
        if n == 0:
            break
        blocks.append(n)
    for b in blocks[used:]:
        offs += block_bytes(b)
    return offs, i


def fill_device(img, base, block, blocks):
    """One save FILLER over every block from 2 (blocks 0 and 1 are the format's): the device has no room left."""
    n = blocks - 2
    usable = block - 4
    data = n * (block - 6) - 30  # BUP_Stat's free size for n blocks (src/game/lib_bup.cpp)
    stream = bytearray(b"FILLER".ljust(11, b"\0") + b"\0" + b"FILLER".ljust(10, b"\0") + bytes(4))
    stream += data.to_bytes(4, "big")
    for b in range(3, blocks):
        stream += b.to_bytes(2, "big")
    stream += bytes(2) + bytes(data)
    assert len(stream) == n * usable, (len(stream), n * usable)
    for i in range(n):
        at = base + (2 + i) * block
        img[at:at + 4] = b"\x80\x00\x00\x00" if i == 0 else bytes(4)
        img[at + 4:at + block] = stream[i * usable:(i + 1) * usable]


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("variant", choices=["badheader", "full"])
    ap.add_argument("src")
    ap.add_argument("dst")
    ap.add_argument("--name", default="DAYTONA")
    a = ap.parse_args(argv)
    img = bytearray(open(a.src, "rb").read())
    if a.variant == "full":
        # full: from an image with no save, both memories taken by one filler save each (0x0601e958: no room on
        # any device, result 4, "no room" at the boot).
        fill_device(img, 0, 64, INTERNAL // BLOCK)
        fill_device(img, INTERNAL, 512, 0x80000 // 512)
        open(a.dst, "xb").write(img)  # never overwrite a pinned image
        print("wrote", a.dst)
        return 0
    first = find_save(img, a.name)
    if first is None:
        print("no save named %s on the internal memory" % a.name)
        return 1
    offs, data = stream_offsets(img, first)
    at = offs[data]
    print("save at block %d, data from image offset 0x%x: %s" % (first, at, bytes(img[o] for o in offs[data:data + 16])))
    img[at] ^= 0xff
    open(a.dst, "xb").write(img)  # never overwrite a pinned image
    print("wrote", a.dst)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
