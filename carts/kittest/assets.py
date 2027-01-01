"""Data that tells where it lies: each word is made from its own place, so a wrong read shows where it came from.
Five of the card's blocks of 64 KB, so that a card can store it in pieces."""
import struct
WORDS = 320 * 1024 // 4
def assets():
    field = b"".join(struct.pack("<I", (i * 0x9e3779b1 + 0x3c6ef372) & 0xffffffff) for i in range(WORDS))
    return {"FIELD": field, "NOTE": b"This text was read and checked\0", "TILE": bytes(range(1, 241))}
