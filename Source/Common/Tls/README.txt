Mbed TLS 4.1.2 (long-term support), with the TF-PSA-Crypto that comes with it, from
https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-4.1.2/mbedtls-4.1.2.tar.bz2. License: Apache 2.0, see Original/LICENSE.
SHA-256 392215e5e4846df04e2f4c4516079303bd73edde837d8f3e68fb4d4d7ddf0126 mbedtls-4.1.2.tar.bz2

The .c and .h files in Original are unchanged. Not there: the tests, the documents, the tools, and the drivers "everest" and "p256-m",
which are other versions of what "builtin" has.

Ours are TlsConfig.h and CryptoConfig.h, which say what is in it, TlsPlatform.cpp, which is what it needs from TediOS, and
TlsConnection, which applications use. Library.txt tells the build where the files are.

To update: replace the directories in Original with those of a newer release.
