#!/bin/sh
# gen_config.sh - Generate config.h and config.inc from config/config.env
#
# Usage:
#   ./gen_config.sh <input_env_file> <output_header_file> [output_asm_inc_file]
#
# Example:
#   ./gen_config.sh config/config.env src/kernel/include/kernel/config.h src/kernel/include/kernel/config.inc
#
# Arch families:
#   config.env must contain 'arch_family = <family>' (e.g. x86, arm). The script then also
#   loads <family>-config.env from the same directory (e.g. config/x86-config.env) and merges
#   it on top of config.env: if a key is in both files, the arch file's value wins.
#   Everything ends up in the single config.h / config.inc.
#
# Rules:
#   - Lines starting with '#' or blank lines are skipped.
#   - Inline comments (anything after '#') are stripped from values.
#   - key = value  ->  #define CONFIG_<KEY_UPPER> value      (if value is 0/1 or numeric)
#                  ->  #define CONFIG_<KEY_UPPER> "value"    (otherwise, treated as string)
#   - Whitespace around key/value is trimmed.
#   - config.inc mirrors config.h using NASM %define, for use with %if/%ifdef.
#     Numeric values emit %define CONFIG_X value (usable in %if).
#     String values emit %define CONFIG_X (no value) so %ifdef still works,
#     since NASM %if cannot evaluate string literals the way C's #if can't either.

set -eu

IN="${1:-config/config.env}"
OUT="${2:-src/kernel/include/kernel/config.h}"
OUT_ASM="${3:-}"

if [ ! -f "$IN" ]; then
    echo "gen_config.sh: input file '$IN' not found" >&2
    exit 1
fi

# Find the arch family in the common file, then load <family>-config.env from the same
# directory. Later file wins: arch values override common values with the same name
# (a _raw / _char suffix does not count as a different name when overriding).
ARCH_FAMILY=$(sed -n 's/^[[:space:]]*arch_family[[:space:]]*=[[:space:]]*\([^#[:space:]]*\).*/\1/p' "$IN" | tail -n 1)
if [ -z "$ARCH_FAMILY" ]; then
    echo "gen_config.sh: no 'arch_family' key found in '$IN'" >&2
    exit 1
fi

ARCH_FILE="$(dirname "$IN")/${ARCH_FAMILY}-config.env"
if [ ! -f "$ARCH_FILE" ]; then
    echo "gen_config.sh: arch config '$ARCH_FILE' not found (arch_family = $ARCH_FAMILY)" >&2
    exit 1
fi

MERGED=$(mktemp)
cat "$IN" "$ARCH_FILE" | awk '
{
    t = $0
    sub(/^[ \t]+/, "", t)
    if (t == "" || substr(t, 1, 1) == "#" || index(t, "=") == 0) next
    k = substr(t, 1, index(t, "=") - 1)
    gsub(/[ \t]+$/, "", k)
    b = tolower(k)
    sub(/_(raw|char)$/, "", b)
    if (!(b in seen)) { order[++n] = b; seen[b] = 1 }
    val[b] = $0
}
END { for (i = 1; i <= n; i++) print val[order[i]] }
' > "$MERGED"

OUT_DIR=$(dirname "$OUT")
mkdir -p "$OUT_DIR"

TMP=$(mktemp)

{
    echo "/* AUTO-GENERATED FILE - DO NOT EDIT BY HAND"
    echo " * Generated from $IN + $ARCH_FILE by scripts/gen_config.sh"
    echo " */"
    echo "#pragma once"
    echo
} > "$TMP"

TMP_ASM=""
if [ -n "$OUT_ASM" ]; then
    ASM_OUT_DIR=$(dirname "$OUT_ASM")
    mkdir -p "$ASM_OUT_DIR"
    TMP_ASM=$(mktemp)
    {
        echo "; AUTO-GENERATED FILE - DO NOT EDIT BY HAND"
        echo "; Generated from $IN + $ARCH_FILE by scripts/gen_config.sh"
        echo
    } > "$TMP_ASM"
fi

while IFS= read -r raw_line || [ -n "$raw_line" ]; do
    line="$raw_line"

    # Strip a full-line comment (line starts with # after trimming leading spaces)
    trimmed_check=$(printf '%s' "$line" | sed 's/^[[:space:]]*//')
    case "$trimmed_check" in
        '#'*|'') continue ;;
    esac

    # Must contain '='
    case "$line" in
        *=*) : ;;
        *) continue ;;
    esac

    key=$(printf '%s' "$line" | cut -d'=' -f1)
    val=$(printf '%s' "$line" | cut -d'=' -f2-)

    # Strip inline comment from value (anything after #)
    val=$(printf '%s' "$val" | sed 's/#.*//')

    # Trim leading/trailing whitespace from key and val
    key=$(printf '%s' "$key" | sed 's/^[[:space:]]*//; s/[[:space:]]*$//')
    val=$(printf '%s' "$val" | sed 's/^[[:space:]]*//; s/[[:space:]]*$//')

    [ -z "$key" ] && continue

    if [ "$key" = "config" ]; then
        continue
    fi

    # Keys ending in _raw are emitted unquoted (raw token), suffix stripped from macro name
    # Keys ending in _char are emitted as a character constant, suffix stripped too
    is_raw=0
    is_char=0
    case "$key" in
        *_raw)
            is_raw=1
            key=${key%_raw}
            ;;
        *_char)
            is_char=1
            key=${key%_char}
            ;;
    esac

    # Uppercase the key, replace any non-alnum with underscore
    key_upper=$(printf '%s' "$key" | tr '[:lower:]' '[:upper:]' | sed 's/[^A-Z0-9_]/_/g')

    # Character constants: C gets 'c', NASM gets the numeric code (usable in %if / db)
    # Accepted values: a single character, \n \t \r \0 \\ \' or \xNN
    # (values are whitespace-trimmed and '#' starts a comment, so use \x20 for a space, \x23 for '#')
    if [ "$is_char" = "1" ]; then
        case "$val" in
            '\n') c_lit="'\\n'";  c_num=10 ;;
            '\t') c_lit="'\\t'";  c_num=9 ;;
            '\r') c_lit="'\\r'";  c_num=13 ;;
            '\0') c_lit="'\\0'";  c_num=0 ;;
            '\\') c_lit="'\\\\'"; c_num=92 ;;
            "\\'") c_lit="'\\''"; c_num=39 ;;
            '\x'[0-9A-Fa-f][0-9A-Fa-f])
                c_lit="'${val}'"
                c_num=$((0x${val#'\x'}))
                ;;
            ?)
                if [ "$val" = "'" ]; then
                    c_lit="'\\''"
                else
                    c_lit="'${val}'"
                fi
                c_num=$(printf '%d' "'$val")
                ;;
            *)
                printf '%s\n' "gen_config.sh: bad char value '$val' for key '${key}_char' (use one character, or one of: \\n \\t \\r \\0 \\\\ \\' \\xNN)" >&2
                exit 1
                ;;
        esac
        printf '%s\n' "#define CONFIG_${key_upper} ${c_lit}" >> "$TMP"
        if [ -n "$TMP_ASM" ]; then
            printf '%s\n' "%define CONFIG_${key_upper} ${c_num}" >> "$TMP_ASM"
        fi
        continue
    fi

    # Classify the value as one of: decimal | hex | long | string
    # decimal: [0-9]+           e.g. 0, 1, 250
    # hex:     0x[0-9A-Fa-f]*   e.g. 0xFF, 0x1000
    # long:    [0-9]+L or l     e.g. 100L
    # anything else -> string
    kind=string
    case "$val" in
        [0-9]*)
            case "$val" in
                *[!0-9]*) ;;      # has a non-digit -> not plain decimal, fall through
                *) kind=decimal ;;
            esac
            ;;
    esac
    if [ "$kind" = "string" ]; then
        case "$val" in
            0x*|0X*)
                hex_digits=$(printf '%s' "$val" | sed 's/^0[xX]//')
                case "$hex_digits" in
                    ''|*[!0-9A-Fa-f]*) ;;   # empty or non-hex char present -> stays string
                    *) kind=hex ;;
                esac
                ;;
        esac
    fi
    if [ "$kind" = "string" ]; then
        case "$val" in
            *[Ll])
                long_digits=$(printf '%s' "$val" | sed 's/[Ll]$//')
                case "$long_digits" in
                    ''|*[!0-9]*) ;;   # empty or non-digit before the L -> stays string
                    *) kind=long ;;
                esac
                ;;
        esac
    fi

    case "$kind" in
        decimal|hex)
            echo "#define CONFIG_${key_upper} ${val}" >> "$TMP"
            if [ -n "$TMP_ASM" ]; then
                # NASM understands both plain decimal and 0x hex natively
                echo "%define CONFIG_${key_upper} ${val}" >> "$TMP_ASM"
            fi
            ;;
        long)
            # C keeps the L suffix; NASM has no such suffix, so strip it there
            echo "#define CONFIG_${key_upper} ${val}" >> "$TMP"
            if [ -n "$TMP_ASM" ]; then
                echo "%define CONFIG_${key_upper} ${long_digits}" >> "$TMP_ASM"
            fi
            ;;
        string)
            if [ "$is_raw" = "1" ]; then
                echo "#define CONFIG_${key_upper} ${val}" >> "$TMP"
                if [ -n "$TMP_ASM" ]; then
                    echo "%define CONFIG_${key_upper} ${val}" >> "$TMP_ASM"
                fi
            else
                echo "#define CONFIG_${key_upper} \"${val}\"" >> "$TMP"
                if [ -n "$TMP_ASM" ]; then
                    # No value in NASM form -> %ifdef works, %if (value) does not
                    echo "%define CONFIG_${key_upper}" >> "$TMP_ASM"
                fi
            fi
            ;;
    esac
done < "$MERGED"
rm -f "$MERGED"

mv "$TMP" "$OUT"
echo "gen_config.sh: wrote $OUT"

if [ -n "$OUT_ASM" ]; then
    mv "$TMP_ASM" "$OUT_ASM"
    echo "gen_config.sh: wrote $OUT_ASM"
fi