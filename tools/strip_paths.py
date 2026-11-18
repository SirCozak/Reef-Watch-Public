# PlatformIO pre-script: keep the builder's home folder (and so their user name) out of the firmware.
# Source paths end up in the firmware through __FILE__ (asserts and log messages); this rewrites
# "C:/Users/<name>/..." or "/home/<name>/..." to "~/...".
Import("env")
import os

home = os.path.expanduser("~")
for p in sorted({home, home.replace("\\", "/")}):
    env.Append(CCFLAGS=["-fmacro-prefix-map=%s=~" % p])
