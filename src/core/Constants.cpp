#include "Constants.h"

namespace odin {

// 0x65F9B0
const uint8_t kMd5Padding[64] = {
    0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

// 0x409D50
const char* const kSamsungPublicKey1 =
    "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEArAZcYXBSRShUD2GIOcY0\n"
    "BePsRLmmKgRS9HlfI34bdiR57jU+F2KPVJ4pEPP/Csf18ru+jO567BdhxX2OX1mk\n"
    "vomaJIOh/lSQ9w2oSrPyU6Fg16o1aLeM7reY3VffcnGXs90f2AifdD2IfOu5IoJR\n"
    "bclvoW4Lx7FloGP0/K0m/jQoC8ZIeAsYPtqlM1i2m7wWwsK5gv+YYyUS+BOxT2WY\n"
    "k+ocBiZQdNdDqYUxXHKnMHMFH1NHlUoSHn3E/tdXPi/H5fYXSGhr9bOyw08VHmU+\n"
    "cQ40M5UqrsCo3Z4td0g0TrSgF+7B1QfdDUQt/+TiSyzdscVD3APSLQaARq52DOja\n"
    "7wIDAQAB\n";

const char* const kSamsungPublicKey2 =
    "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuUSSDveip//nbiCqjUJA\n"
    "1FoJ07m1qQucd5FTRIveemzZZC0OGiepFEg3/rk26XFmhFN7d7kF7+8wot9wYThp\n"
    "wD6wYYQumrBxfs7Whqe8gxXWTxClW6NTK25C2oiWMNqaDSmJR6P9wSJnbb71clBa\n"
    "CzLaFJsMxiCL4NmaZRnJrvmtT1LP3L44FzLXNR7rVWUxGj/PyYy3XNi7ivw2c/iS\n"
    "awR51Giu7A2oxKYOqhaBbRh+SYwGnlWpQdEdibD/b3wxY4INEZ0YqnV3TK8OGCwf\n"
    "VuPgY1dO0aRFLKSIrBHARX1VAdvOkzfZSKxt4sjiMP7uEA2BzBUzrjh0XfiYkav/\n"
    "uQIDAQAB\n";

// 0x40C760
const char* const kManifestAesKey = "zlrkqtdmfanjfhwj";
const char* const kManifestAesIv  = "dlrpdkdlqmdltlqd";

// 0x40CC90 (SHA-256 of 90-byte internal marker)
const uint8_t kExpectedModelSha256[32] = {
    0xD1, 0xA0, 0xA3, 0xC7, 0x08, 0xCA, 0xE3, 0x83,
    0x93, 0xB5, 0x1C, 0xE8, 0x66, 0x81, 0x81, 0x6A,
    0xE6, 0x9C, 0x11, 0x6C, 0x19, 0x69, 0x80, 0xF5,
    0xBF, 0x45, 0xB6, 0x14, 0xCF, 0x8B, 0x11, 0x3F
};

// 0x40CE40 (SHA-256 of 11-byte partition bypass marker)
const uint8_t kExpectedBypassSha256[32] = {
    0x4D, 0xD0, 0x90, 0xBC, 0xA4, 0xD2, 0xDF, 0x8A,
    0x7F, 0xDB, 0x56, 0x7B, 0x41, 0xC3, 0x87, 0xA1,
    0xBE, 0xE8, 0xAE, 0x66, 0x4A, 0x9C, 0xCA, 0x0F,
    0x6D, 0xDD, 0x5C, 0x54, 0xDC, 0x8F, 0x89, 0x56
};

} // namespace odin
