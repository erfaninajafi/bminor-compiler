# Phase two: diagnostic interface

Run `bin/bminor --diagnostics=json --highlight=none file.bminor` to obtain a
JSON array on stderr after analysis. The default text format remains unchanged.
Exit 0 means no errors, 1 means source errors, and 2 means invocation or I/O
failure (those operational errors remain plain text). Warnings and info do not
make the exit status fail. Every record contains severity, message, file,
line, column, length, offset, valid and phase. Line and column are one-based;
offset and length count bytes, as in the phase-one token model. EOF/insertion
points have length zero; synthetic invalid locations use zero coordinates and
valid=false. Valid UTF-8 strings are preserved. Semantic error producers will
use this same API in the next passes. JSON integration tests require Python 3.
