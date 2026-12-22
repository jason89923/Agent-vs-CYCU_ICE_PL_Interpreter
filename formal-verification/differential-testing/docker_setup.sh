#!/bin/sh
# Idempotent setup of the Linux container used for bulk runs and minimization.
set -e
if [ ! -x /opt/lean-4.37.1-linux/bin/lake ]; then
  cd /opt && wget -q https://github.com/leanprover/lean4/releases/download/v4.37.1/lean-4.37.1-linux.zip -O lean.zip \
    && unzip -q lean.zip && rm lean.zip
fi
export PATH=/opt/lean-4.37.1-linux/bin:$PATH
for l in OurScheme OurC; do
  if [ ! -d /work/spec/$l/.lake/build/bin ]; then
    rm -rf /work/spec/$l; mkdir -p /work/spec; cp -r /c/build/spec_src/$l /work/spec/$l
    (cd /work/spec/$l && lake build >/dev/null)
  fi
done
mkdir -p /work/harness
[ -f /work/harness/TeacherHarness.class ] || javac -d /work/harness /c/harness/TeacherHarness.java
cd /c && python3 docker_runner.py build >/dev/null
echo setup-ok
