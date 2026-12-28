#!/bin/sh
# platform: host-agnostic -- Mac OS X 10.9 env has no -u; keep signal-mask test inputs fixed.
set -eu
unset AVXEMU_FORCEPATCH AVXEMU_FORCETRAMP AVXEMU_SELFTEST \
  AVXEMU_FAKE_CPUID AVXEMU_CPUID_SET AVXEMU_CPUID_CLR \
  AVXEMU_DISABLE AVXEMU_ASSUME_CAPABLE AVXEMU_NO_REBIND AVXEMU_RELOC \
  AVXEMU_NOCACHE
while [ "$#" -gt 0 ]; do
  case "$1" in
    AVXEMU_*=*) export "$1"; shift ;;
    *) break ;;
  esac
done
exec "$@"
