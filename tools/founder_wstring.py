"""Preserve the full Arduino String length when a Founder response grows."""

from hashlib import sha256


WSTRING_SHA256 = "00ade52f2f236f5d1504ec800addebf9bea1c9dbb18128385d90cd8ed8b5afce"


def founder_wstring(source):
    # Arduino 2.0.17 stores a 32-bit length but narrows it when reallocating.
    # Large JSON payloads can cross 64 KiB repeatedly on PSRAM builds.
    if sha256(source.encode("utf-8")).hexdigest() != WSTRING_SHA256:
        raise ValueError("Review Founder String growth for the changed Arduino WString.cpp")
    return source.replace("uint16_t oldLen = len();", "const auto oldLen = len();")
