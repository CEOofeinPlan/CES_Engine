#!/usr/bin/env bash
set -u

GAME_BIN="${1:-./main_a}"
shift || true

RESTORE_TERMINAL_ONCE=0
INPUT_DEV="${CES_INPUT_DEV:-}"
UDEV_RULE_FILE="/etc/udev/rules.d/99-ces-input.rules"
TEMP_UDEV_ADDED=0

restore_terminal() {
    if [[ "$RESTORE_TERMINAL_ONCE" -eq 1 ]]; then
        return
    fi
    RESTORE_TERMINAL_ONCE=1

    # 1. Alt-Screen verlassen, Attribute/Farben resetten, Bildschirm leeren, Cursor ein
    printf '\033[?1049l\033[0m\033[2J\033[H\033[?25h' > /dev/tty 2>/dev/null || true

    # 2. Falls termios/Echo verstellt wurde, TTY-Status wiederherstellen
    if [[ -n "${OLD_STTY:-}" ]] && [[ -t 0 ]]; then
        stty "$OLD_STTY" 2>/dev/null || true
    fi

    # 3. Falls temporäre udev-Regel angelegt wurde, auf Wunsch wieder aufräumen
    if [[ "$TEMP_UDEV_ADDED" -eq 1 ]] && [[ "${CES_KEEP_UDEV:-0}" != "1" ]]; then
        sudo rm -f "$UDEV_RULE_FILE" 2>/dev/null || true
        sudo udevadm control --reload-rules 2>/dev/null || true
        sudo udevadm trigger --subsystem-match=input 2>/dev/null || true
    fi
}

find_keyboard_dev() {
    local candidate=""

    # Bevorzugt: Symlinks unter /dev/input/by-path/*-kbd
    if [[ -d /dev/input/by-path ]]; then
        for link in /dev/input/by-path/*-kbd; do
            [[ -e "$link" ]] || continue
            candidate="$(readlink -f "$link" 2>/dev/null || true)"
            if [[ -n "$candidate" ]] && [[ -r "$candidate" ]]; then
                printf '%s\n' "$candidate"
                return 0
            fi
        done
    fi

    # Fallback: /proc/bus/input/devices nach Handlers mit eventX durchsuchen
    if [[ -r /proc/bus/input/devices ]]; then
        local in_kbd=0 line ev
        while IFS= read -r line; do
            case "$line" in
                "")
                    in_kbd=0
                    ;;
                "H: Handlers="*)
                    if [[ "$line" == *"kbd"* ]]; then
                        in_kbd=1
                    fi
                    ;;
            esac
            if [[ "$in_kbd" -eq 1 ]] && [[ "$line" == *"event"* ]]; then
                for token in $line; do
                    if [[ "$token" == event[0-9]* ]]; then
                        candidate="/dev/input/$token"
                        if [[ -r "$candidate" ]]; then
                            printf '%s\n' "$candidate"
                            return 0
                        fi
                    fi
                done
            fi
        done < /proc/bus/input/devices
    fi

    # Letzter Fallback: erstes lesbares event*-Device
    for candidate in /dev/input/event*; do
        [[ -e "$candidate" ]] || continue
        if [[ -r "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done

    return 1
}

prepare_input_access() {
    if [[ -n "$INPUT_DEV" ]] && [[ -r "$INPUT_DEV" ]]; then
        return 0
    fi

    if INPUT_DEV="$(find_keyboard_dev)"; then
        export CES_INPUT_DEV="$INPUT_DEV"
        return 0
    fi

    echo "Hinweis: Kein lesbares Keyboard-Device unter /dev/input gefunden." >&2

    # Schnelle Diagnose ausgeben
    if command -v id >/dev/null 2>&1; then
        echo "Aktuelle Gruppen: $(id -nG)" >&2
    fi

    # Prüfen, ob überhaupt event*-Devices existieren (fehlt z. B. in Standard-WSL2)
    local event_nodes=(/dev/input/event*)
    if [[ ! -e "${event_nodes[0]}" ]]; then
        echo "Kein /dev/input/event* vorhanden (in WSL2/Container ggf. nicht durchgereicht)." >&2
        return 1
    fi

    # Falls nicht in Gruppe input: optional Gruppe hinzufügen oder udev-Regel setzen
    if ! id -nG 2>/dev/null | grep -qw "input"; then
        if [[ "${CES_AUTO_FIX_INPUT:-0}" == "1" ]] && command -v sudo >/dev/null 2>&1; then
            echo "Füge $USER zur Gruppe 'input' hinzu (greift voll erst nach Neu-Login)..." >&2
            sudo usermod -aG input "$USER" || true
        fi

        if [[ "${CES_AUTO_UDEV:-0}" == "1" ]] && command -v sudo >/dev/null 2>&1; then
            echo "Setze udev-Regel für /dev/input/event*..." >&2
            printf 'KERNEL=="event*", SUBSYSTEM=="input", GROUP="input", MODE="0660"\n' | sudo tee "$UDEV_RULE_FILE" >/dev/null
            sudo udevadm control --reload-rules
            sudo udevadm trigger --subsystem-match=input
            TEMP_UDEV_ADDED=1
        fi
    fi

    # Erneut prüfen
    if INPUT_DEV="$(find_keyboard_dev)"; then
        export CES_INPUT_DEV="$INPUT_DEV"
        return 0
    fi

    # Falls interaktiv: einmaligen Root-Fallback anbieten
    if [[ -t 0 ]] && command -v sudo >/dev/null 2>&1; then
        printf 'Mit sudo starten, um /dev/input zu lesen? [j/N] ' >&2
        read -r reply
        if [[ "$reply" =~ ^[jJyY]$ ]]; then
            return 2
        fi
    fi

    return 1
}

if [[ -t 0 ]]; then
    OLD_STTY="$(stty -g 2>/dev/null || true)"
fi

trap restore_terminal EXIT INT TERM HUP

prepare_input_access
prep_rc=$?

if [[ "$prep_rc" -eq 2 ]]; then
    sudo -E "$GAME_BIN" "$@"
    rc=$?
else
    "$GAME_BIN" "$@"
    rc=$?
fi

exit "$rc"