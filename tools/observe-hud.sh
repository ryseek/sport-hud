#!/bin/sh
# Optional QNX shell diagnostic, outside both packages. No capture of packets,
# screen pixels, full command lines or route data. Run only on a parked car.
# The local HUD window and remote Guidance graph have different lifetimes.
set -u
samples=${1:-60}
case $samples in *[!0-9]*|????*|'') exit 2 ;; esac
[ "$samples" -ge 1 ] && [ "$samples" -le 180 ] || exit 2

show_sockets() {
    # QNX reports addresses as host.port. Some versions use host:port.
    if ! rows=$(sockstat -4 -c -n -p 30502,30503 2>/dev/null); then
        echo 'sockets=unavailable'
        return
    fi
    echo "$rows" | while read -r user cmd pid fd proto local remote rest; do
        case $pid in *[!0-9]*|'') continue ;; esac
        case $proto in tcp*|TCP*) ;; *) continue ;; esac
        case $remote in
            160.48.199.96[.:]30502) service=Guidance ;;
            160.48.199.96[.:]30503) service=DisplaySink ;;
            *) continue ;;
        esac
        echo "socket=$service pid=$pid command=${cmd##*/} fd=$fd"
    done
}

show_windows() {
    found=no
    # Follow the secondary display's registered windows. Avoid reading every
    # Screen client or opening any of the adjacent bitmap files.
    for display in /dev/screen/[0-9]*/dpy-2; do
        [ -f "$display" ] || continue
        windows=$(sed -n '/^windows = /{s/^windows = //;s/,/ /g;p;}' "$display" 2>/dev/null)
        case $windows in *[!0-9win,\ -]*) continue ;; esac
        for win in $windows; do
            case $win in win-[0-9]*) ;; *) continue ;; esac
            for file in /dev/screen/[0-9]*/"$win"/"$win"; do
                [ -f "$file" ] || continue
                grep -q '^display id = 2$' "$file" 2>/dev/null || continue
                parent=${file%/*/*}
                pid=${parent##*/}
                case $pid in *[!0-9]*|'') continue ;; esac
                found=yes
                type=other
                if grep -q '^id string = 1056$' "$file" 2>/dev/null; then type=factory; fi
                echo "window=$win pid=$pid type=$type"
            done
        done
    done
    if [ "$found" = no ]; then echo 'windows=none-or-unavailable'; fi
}

i=0
while [ "$i" -lt "$samples" ]; do
    i=$((i + 1))
    echo "sample=$i"
    show_sockets
    show_windows
    [ "$i" -ge "$samples" ] || sleep 1
done
