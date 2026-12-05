# Ambiente do ps2dev (v2.0.0). Ajuste PS2DEV para onde o toolchain esta instalado e rode:  . ./env.example.sh
export PS2DEV=${PS2DEV:-/usr/local/ps2dev}
export PS2SDK=$PS2DEV/ps2sdk
export GSKIT=$PS2DEV/gsKit
export PATH=$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2DEV/dvp/bin:$PS2SDK/bin
