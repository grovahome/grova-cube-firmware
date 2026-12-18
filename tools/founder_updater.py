"""OTA-001. Adapt only the pinned Arduino Update source in the Founder build tree."""

from hashlib import sha256


UPDATER_SHA256 = "dabc906469d6c4d4e31bc3cc35aa9a1452122c53c2ce6a790f9583f215e968b5"


def founder_updater(source):
    # read_text normalizes CRLF before comparison. Review ownership and
    # callback order when updating the framework. Never edit the SDK.
    if sha256(source.encode("utf-8")).hexdigest() != UPDATER_SHA256:
        raise ValueError("Review Founder OTA buffer handling for the changed Arduino Updater.cpp")
    source = source.replace('#include "Update.h"', '''#include "Update.h"
// GROVA modification. The global Update instance owns this view until reset.
const uint8_t* grovaOtaHeldHeader = nullptr;''')
    source = source.replace("if (_buffer)\n        delete[] _buffer;", """free(_buffer);
    _skipBuffer = nullptr;
    if (this == &Update) grovaOtaHeldHeader = nullptr;""")
    # The sector is reused during the transfer. Keep the first encrypted
    # block just past it so the two buffers always share one lifetime.
    source = source.replace("malloc(SPI_FLASH_SEC_SIZE)", "malloc(SPI_FLASH_SEC_SIZE + ENCRYPTED_BLOCK_SIZE)")
    begin = source.index("_skipBuffer = (uint8_t*)malloc(skip);")
    end = source.index("memcpy(_skipBuffer, _buffer, skip);", begin)
    return source[:begin] + """_skipBuffer = _buffer + SPI_FLASH_SEC_SIZE;
        if (this == &Update) grovaOtaHeldHeader = _skipBuffer;
        """ + source[end:]
