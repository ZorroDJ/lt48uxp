#!/bin/sh
# labtool-setup.sh — Free48 build + install pipeline with vendor media audit.
#
# This is the maintained superset of the private bootstrap script. It builds
# Free48, installs it, and — when given the original LabTool-48UXP installer —
# audits and installs the vendor data tree (device REZ database for Auto-ID,
# vendor runtime resources) into the selected data
# prefix, verifying every staged file against the media map embedded in the
# installer itself.
#
# Design notes (see README.md in this directory):
#   * The installer for 14.40 is pinned by SHA-256; no other version is
#     accepted yet.
#   * ../microshit/istool reads the installer's outer media map (size,
#     compressed size, offset, content MD5 per file) without executing the
#     installer. The cabinet payload codec is proprietary, so the staged tree
#     itself is produced by running the vendor installer once (for example
#     under Wine); every file of the staged tree is then verified against the
#     media map before anything is copied system-wide.
#   * The pipeline never executes staged content and never programs hardware.
#
# Usage:
#   labtool-setup.sh [build]                 configure + compile (no installer needed)
#   labtool-setup.sh install [--exe F]       build + install Free48 binary
#   labtool-setup.sh data [--exe F] [--stage D]
#                                            audit + install vendor data (REZ!) to /opt
#   labtool-setup.sh verify-data ...         audit only, no system changes
#   labtool-setup.sh all      ...            install + data
#
# Environment (all optional):
#   LT48_PREFIX        Free48 install prefix     (default ~/.local/opt/labtool48-uxp)
#   LT48_DATA_PREFIX   vendor data root          (existing /opt or ~/.local)
#   LT48_BUILD_DIR     build directory           (default <repo>/build)
#   LT48_STAGE_DIR     staged installer output   (default: auto-detect)
#   LT48_SETUP_EXE     installer exe             (default: ./install/*.exe)
#   APT_CHECK          check build deps via dpkg (default yes; no = skip)
#   APT_CONFIRM        apt install without asking (default no = interactive)
#
# Supported installer: LabTool-48UXP 14.40 (hash pinned below).
# With no arguments the default action is "install" (build + install binary).
# Run with help |-h|--help for the full usage.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_DIR=$(CDPATH= cd -- "${SCRIPT_DIR}/.." && pwd)
MICROSHIT_DIR=${PROJECT_DIR}/microshit

PREFIX=${LT48_PREFIX:-${HOME}/.local/opt/labtool48-uxp}
# Vendor data root: keep the shared /opt location when it exists (vendor
# AppImage layout), otherwise fall back to a fully user-owned tree under
# ~/.local, so "status" and the desktop entry stay truthful after the vendor
# files are removed.
if [ -n "${LT48_DATA_PREFIX:-}" ]; then
    DATA_PREFIX=$LT48_DATA_PREFIX
elif [ -d /opt/labtool48/current/usr/share/labtool48 ]; then
    DATA_PREFIX=/opt/labtool48
elif [ -d "${HOME}/.local/share/labtool48/current/usr/share/labtool48" ]; then
    DATA_PREFIX=${HOME}/.local/share/labtool48
else
    DATA_PREFIX=${HOME}/.local/share/labtool48
fi
BUILD_DIR=${LT48_BUILD_DIR:-${PROJECT_DIR}/build}
STAGE_DIR=${LT48_STAGE_DIR:-}
SETUP_EXE=${LT48_SETUP_EXE:-}

# --- 14.40 pins -------------------------------------------------------------
SETUP_SHA256_1440=84a5df8c1bbb292633690b4362b612d32302153a7689053e5140ece7a4f55277
MD5_MAIN_EXE=a2be4b4457ca79bc7b0fb65c6824a791
MD5_MAIN_EXE_PATCHED=6204639511b25c8f454e4b3443df7c10
MD5_DEV_REZ=f5f269a1c83e7cb9f61033a2aee1db71
MD5_ANY_REZ=a826ab54e0e17556965e2bfe0c404bcc
MD5_HELP_CHM=9b5bb7b7c417beeb699a31bc3b9de14e
MD5_APP_ICO=8b49157efc9192a6727defe7ec869925
SUPPORTED_VERSION=14.40

CACHE_DIR=${DATA_PREFIX}/current/usr/share/labtool48/private-cache
APP_DIR=${DATA_PREFIX}/current/usr/share/labtool48/app
CONFIG_DIR=${XDG_CONFIG_HOME:-${HOME}/.config}/labtool48uxp

warn() { printf '%s\n' "$*" >&2; }
die() { warn "labtool-setup: $*"; exit 2; }

usage() {
    cat <<'USAGE'
labtool-setup.sh — Free48 build + install pipeline with vendor media audit

Usage:
  install/labtool-setup.sh [ACTION] [OPTIONS]

Actions (default without arguments: install):
  build         configure + compile (no installer needed)
  install       build + install the Free48 binary, then report vendor-data
                status (which REZ Auto-ID databases are present/missing)
  status        desktop check + vendor-data status + provenance; no changes
  data          audit + install vendor data (REZ databases!) to the data prefix
  verify-data   audit only, no changes
  all           install + data
  clean-all     remove the Free48 install prefix, desktop entry and icon
                (vendor data is kept)
  help          this help

Options:
  --exe PATH      LabTool-48UXP installer exe (default: ./install/*.exe)
  --stage DIR     staged installer output tree (e.g. the Wine install dir)
  --no-apply      with "data": verify but do not copy anything
  --register-db   register the cache as the active Free48 database even for
                  non-default data prefixes

Environment:
  LT48_PREFIX       Free48 install prefix    (default ~/.local/opt/labtool48-uxp)
  LT48_DATA_PREFIX  vendor data root        (existing /opt layout, otherwise
                                            ~/.local/share/labtool48)
  LT48_BUILD_DIR    build directory         (default <repo>/build)
  LT48_STAGE_DIR    staged installer tree   (default: --stage)
  LT48_SETUP_EXE    installer exe           (default: --exe)
  LT48_STAGE_DIRS   colon-separated candidate staged trees for auto-detection
                    (default includes ~/labtool48/wine-lb48/app and Wine roots)
  APT_CHECK         check build deps via dpkg (default yes; no = skip)
  APT_CONFIRM       apt install without asking (default no = interactive)

Examples:
  install/labtool-setup.sh                        # build + install binary
  install/labtool-setup.sh all --exe ..._1440_WIN10.exe --stage "wine dir"
  install/labtool-setup.sh verify-data --exe ... --stage ...
USAGE
    exit 0
}

# Interactive prompt: only when stdin is a real terminal (or FORCE_ASK=yes
# for tests), so CI/pipes keep failing loudly instead of hanging.
is_interactive() {
    if [ "${FORCE_ASK:-no}" = yes ]; then return 0; fi
    if [ -t 0 ] && [ -t 2 ]; then return 0; fi
    return 1
}

# ask_existing_path PROMPT [DEFAULT] -> prints the path, returns 1 on cancel
ask_existing_path() {
    prompt=$1
    default=${2:-}
    if [ -n "$default" ]; then prompt="${prompt} [${default}]"; fi
    printf '%s: ' "$prompt" >&2
    IFS= read -r answer || return 1
    while :; do
        if [ -z "$answer" ]; then answer=$default; fi
        if [ -z "$answer" ]; then return 1; fi
        if [ -e "$answer" ]; then
            printf '%s\n' "$answer"
            return 0
        fi
        printf 'labtool-setup: percorso inesistente: %s (vuoto per annullare)\n' \
            "$answer" >&2
        printf '%s: ' "$prompt" >&2
        IFS= read -r answer || return 1
    done
}

resolve_installer() {
    if [ -n "$SETUP_EXE" ]; then
        [ -f "$SETUP_EXE" ] || die "installer not found: $SETUP_EXE"
        printf '%s\n' "$SETUP_EXE"
        return 0
    fi
    found=
    for candidate in "${SCRIPT_DIR}"/*.[eE][xX][eE]; do
        [ -f "$candidate" ] || continue
        if [ -n "$found" ]; then
            die "several installer exe candidates in ${SCRIPT_DIR}; pass --exe"
        fi
        found=$candidate
    done
    if [ -z "$found" ] && is_interactive; then
        printf 'Serve l'"'"'installer originale LabTool-48UXP %s: da esso si verificano\n' \
            "$SUPPORTED_VERSION" >&2
        printf 'e si installano le basi dati REZ che Auto-ID usa per il riconoscimento.\n' >&2
        printf 'Puoi anche solo copiarlo in %s e rilanciare.\n' "$SCRIPT_DIR" >&2
        exe_prompt='percorso dell'"'"'installer .exe'
        asked=$(ask_existing_path "$exe_prompt") || asked=
        if [ -n "$asked" ]; then
            found=$asked
            SETUP_EXE=$found
        fi
    fi
    [ -n "$found" ] || die "no installer exe; pass --exe /path/to/LT48UXP_1440_WIN10.exe"
    printf '%s\n' "$found"
}

ensure_istool() {
    ensure_packages
    make -C "$MICROSHIT_DIR" >/dev/null
}

sha256_of() {
    sha256sum "$1" | awk '{print $1}'
}

check_installer() {
    installer=$1
    sha=$(sha256_of "$installer")
    if [ "$sha" != "$SETUP_SHA256_1440" ]; then
        die "installer sha256 mismatch (want ${SUPPORTED_VERSION} ${SETUP_SHA256_1440}, got $sha)"
    fi
    ensure_istool
    istool=${MICROSHIT_DIR}/istool
    "$istool" identify "$installer" \
        "$MD5_MAIN_EXE" "$MD5_DEV_REZ" "$MD5_ANY_REZ" \
        "$MD5_HELP_CHM" "$MD5_APP_ICO" >/dev/null ||
        die "installer media map does not match the pinned ${SUPPORTED_VERSION} inventory"
    printf 'installer OK: %s (%s, media map audited by istool)\n' \
        "$installer" "$SUPPORTED_VERSION"
}

find_stage_dir() {
    if [ -n "$STAGE_DIR" ]; then
        [ -d "$STAGE_DIR" ] || die "stage dir not found: $STAGE_DIR"
        printf '%s\n' "$STAGE_DIR"
        return 0
    fi
    if is_interactive; then
        printf 'Senza --stage i file vendor vengono estratti direttamente\n' >&2
        printf "dall'installer con istool. Vuoi usare comunque un tree\n" >&2
        printf 'gia estratto (es. installazione Wine)? [y/N] ' >&2
        IFS= read -r answer || return 0
        case $answer in
        y|Y|si|s|S|yes) ;;
        *) return 0 ;;
        esac
        asked=$(ask_existing_path "percorso della cartella estratta") || asked=
        if [ -n "$asked" ]; then
            STAGE_DIR=$asked
            printf '%s\n' "$STAGE_DIR"
            return 0
        fi
    fi
    return 0
}

md5_of() {
    md5sum "$1" | awk '{print $1}'
}

# verify_stage INSTALLER STAGE  -> prints counts; dies when criticals missing
verify_stage() {
    installer=$1
    stage=$2
    istool=${MICROSHIT_DIR}/istool
    total=0
    matched=0
    rez=0
    rez_matched=0
    matched_names=
    for pinned in "dev48uxp.rez:$MD5_DEV_REZ" "WLT48UXP.chm:$MD5_HELP_CHM" \
        "WLT48UXP.ico:$MD5_APP_ICO"; do
        pinned_name=${pinned%%:*}
        pinned_md5=${pinned#*:}
        [ -f "$stage/$pinned_name" ] &&
            [ "$(md5_of "$stage/$pinned_name")" = "$pinned_md5" ] ||
            die "file 14.40 mancante o non corrispondente: $pinned_name"
    done
    for file in "$stage"/*; do
        [ -f "$file" ] || continue
        total=$((total + 1))
        case ${file##*/} in
        *.rez) rez=$((rez + 1)) ;;
        esac
        digest=$(md5_of "$file")
        if "$istool" has-md5 "$installer" "$digest" >/dev/null 2>&1; then
            matched=$((matched + 1))
            case ${file##*/} in
            *.rez) rez_matched=$((rez_matched + 1)) ;;
            esac
            matched_names="${matched_names} ${file##*/}"
        else
            case ${file##*/} in
            *.rez) die "REZ non verificato: ${file##*/}" ;;
            esac
        fi
    done
    # WLT48UXP.exe: accept either the pristine vendor exe shipped inside the
    # installer or the known locally-patched build already used by this
    # machine's install; report which one was found.
    exe_pristine=no
    exe_patched=no
    if [ -f "$stage/WLT48UXP.exe" ]; then
        case "$(md5_of "$stage/WLT48UXP.exe")" in
        "$MD5_MAIN_EXE") exe_pristine=yes ;;
        "$MD5_MAIN_EXE_PATCHED") exe_patched=yes ;;
        esac
    fi
    for wanted in dev48uxp.rez WLT48UXP.chm WLT48UXP.ico; do
        case " $matched_names " in
        *" $wanted "*) ;;
        *) die "staged tree lacks a verified $wanted (media-map md5 mismatch or missing)" ;;
        esac
    done
    [ "$rez" -ge 46 ] && [ "$rez_matched" -eq "$rez" ] ||
        die "14.40 richiede almeno 46 REZ tutti verificati; trovati ${rez_matched}/${rez}"
    if [ "$exe_pristine" = yes ]; then
        printf 'main exe: pristine vendor build (media-map md5)\n'
    elif [ "$exe_patched" = yes ]; then
        printf 'main exe: known locally-patched build (md5 %s)\n' \
            "$MD5_MAIN_EXE_PATCHED"
    else
        die "WLT48UXP.exe md5 matches neither the installer payload nor the known patched build"
    fi
    printf 'stage OK: %s — %d/%d files media-verified, %d/%d REZ databases\n' \
        "$stage" "$matched" "$total" "$rez_matched" "$rez"
}

# Build dependencies (same set the private bootstrap script has always
# enforced): check before compiling, offer to install what is missing.
# Non-interactive when APT_CONFIRM=yes; skipped entirely with APT_CHECK=no.
PACKAGES="build-essential cmake pkg-config python3 zlib1g-dev libgtk-4-dev libusb-1.0-0-dev"

is_package_installed() {
    dpkg-query -W -f='${Status}' "$1" 2>/dev/null | grep -q 'install ok installed'
}

missing_packages() {
    for pkg in $PACKAGES; do
        is_package_installed "$pkg" || printf '%s\n' "$pkg"
    done
}

ensure_packages() {
    [ "${APT_CHECK:-yes}" = yes ] || return 0
    missing=$(missing_packages)
    [ -z "$missing" ] && return 0
    printf 'Pacchetti apt mancanti:\n' >&2
    printf '  %s\n' $missing >&2
    if [ "${APT_CONFIRM:-no}" != yes ]; then
        printf 'Installo i pacchetti mancanti con sudo? [s/N] ' >&2
        read -r answer || answer=''
        case $answer in
        s|S|si|Si|SI|y|Y|yes|Yes) ;;
        *) die "installazione annullata; installa i pacchetti elencati e riprova (o forza con APT_CONFIRM=yes)" ;;
        esac
    fi
    sudo apt-get update
    # shellcheck disable=SC2086
    sudo apt-get install -y $missing
    missing=$(missing_packages)
    [ -z "$missing" ] || die "pacchetti ancora mancanti: $missing"
}

sudo_copy_tree() {
    src=$1
    dst=$2
    if [ ! -d "$dst" ]; then
        sudo mkdir -p "$dst"
    fi
    sudo cp -a "$src"/. "$dst"/
    sudo chmod -R a+rX "$dst"
}

copy_into_user_dir() {
    src=$1
    dst=$2
    mkdir -p "$dst"
    cp -a "$src"/. "$dst"/
}

# Extract the vendor payload straight from the installer with the bundled
# istool ( InstallShield ISc( reader, MIT-derived format work ) and keep only
# the media-map-verified files: they are exactly what a real 14.40 install
# deploys. install/LT48UXP_1440_WIN10.exe is the user's own drop; nothing
# vendor is committed here.
extract_stage() {
    installer=$1
    ensure_istool
    istool=${MICROSHIT_DIR}/istool
    extract_dir=$(mktemp -d "${TMPDIR:-/tmp}/free48-extract.XXXXXX")
    "$istool" extract "$installer" "$extract_dir" > "$extract_dir/.istool.log" 2>&1 ||
        { cat "$extract_dir/.istool.log" >&2; die "estrazione installer fallita"; }
    for file in "$extract_dir"/*; do
        [ -f "$file" ] || continue
        digest=$(md5_of "$file")
        "$istool" has-md5 "$installer" "$digest" >/dev/null 2>&1 || rm -f -- "$file"
    done
    printf 'extract OK: %s
' "$extract_dir"
}

do_data() {
    installer=$1
    stage=$2
    apply=$3
    extracted_stage=
    check_installer "$installer"
    if [ -z "$stage" ]; then
        extract_stage "$installer"
        stage=$extract_dir
        extracted_stage=$stage
    fi
    verify_stage "$installer" "$stage"
    if [ "$apply" != yes ]; then
        [ -z "$extracted_stage" ] || rm -rf -- "$extracted_stage"
        printf 'verify-data: no changes performed.\n'
        return 0
    fi
    bin=${PREFIX}/bin/labtool48
    [ -x "$bin" ] || die "installa prima Free48, oppure usa all"
    # Build and verify the cache in a new directory before replacing anything.
    # The cache contains more than REZ files (idle FPGA, manifest, objects).
    data_work=$(mktemp -d "${TMPDIR:-/tmp}/free48-data.XXXXXX")
    cleanup() {
        rm -rf -- "$data_work"
        [ -z "$extracted_stage" ] || rm -rf -- "$extracted_stage"
    }
    trap cleanup EXIT
    "$bin" cache import "$stage" "$data_work/cache" > "$data_work/import.log" 2>&1 || {
        cat "$data_work/import.log" >&2
        die "cache import fallita"
    }
    "$bin" cache verify "$data_work/cache" > "$data_work/verify.log" 2>&1 || {
        cat "$data_work/verify.log" >&2
        die "cache verify fallita"
    }
    case "$DATA_PREFIX" in
    "${HOME}"/*|/tmp/*)
        copy_into_user_dir "$stage" "$APP_DIR"
        copy_into_user_dir "$data_work/cache" "$CACHE_DIR"
        ;;
    *)
        sudo_copy_tree "$stage" "$APP_DIR"
        sudo_copy_tree "$data_work/cache" "$CACHE_DIR"
        ;;
    esac
    confirm_data_copy "$installer"
    "$bin" cache verify "$CACHE_DIR" > "$data_work/installed.log" 2>&1 || {
        cat "$data_work/installed.log" >&2
        die "verifica della cache installata fallita"
    }
    data_stamp_write "$installer" "$stage"
    cleanup
    trap - EXIT
}

# Desktop integration (Wayland/GNOME and friends): the binary prefix only
# carries share/applications and icons inside itself; what actually shows up
# in the application grid is the XDG entry below, plus the icon in the user
# hicolor tree. Both are verified after writing.
XDG_APPS_DIR=${XDG_DATA_HOME:-${HOME}/.local/share}/applications
XDG_ICONS_ROOT=${XDG_DATA_HOME:-${HOME}/.local/share}/icons/hicolor
DESKTOP_APP_ID=com.labtool48uxp.LabTool48
DESKTOP_ENTRY=${XDG_APPS_DIR}/${DESKTOP_APP_ID}.desktop
LEGACY_DESKTOP_ENTRY=${XDG_APPS_DIR}/labtool48-uxp.desktop
DESKTOP_ICON_NAME=labtool48-uxp

desktop_write() {
    bin=${PREFIX}/bin/labtool48-gtk
    [ -x "$bin" ] || die "manca ${bin}; installa prima il binario"
    prefix_svg=${PREFIX}/share/icons/hicolor/scalable/apps/${DESKTOP_ICON_NAME}.svg
    [ -f "$prefix_svg" ] || die "manca ${prefix_svg}; installazione incompleta"
    mkdir -p "$XDG_APPS_DIR" "${XDG_ICONS_ROOT}/scalable/apps"
    cp "$prefix_svg" "${XDG_ICONS_ROOT}/scalable/apps/${DESKTOP_ICON_NAME}.svg"
    exec_env="LABTOOL48_INSTALLATION=${CACHE_DIR} LABTOOL48_FX2_FIRMWARE=${CONFIG_DIR}/fx2-firmware.hex LABTOOL48_IDENTITY_APPLET=${CONFIG_DIR}/identity-applet.bin"
    {
        printf '[Desktop Entry]\n'
        printf 'Type=Application\n'
        printf 'Name=Free48\n'
        printf 'Comment=Free48 — independent LabTool-48/48UXP programmer frontend\n'
        printf 'Icon=%s\n' "$DESKTOP_ICON_NAME"
        printf 'StartupWMClass=%s\n' "$DESKTOP_APP_ID"
        printf 'Exec=env %s "%s"\n' "$exec_env" "$bin"
        printf 'TryExec=%s\n' "$bin"
        printf 'Terminal=false\n'
        printf 'Categories=Development;Electronics;\n'
        printf 'Keywords=EPROM;EEPROM;Flash;device programmer;\n'
    } > "$DESKTOP_ENTRY"
    # Keep old shortcuts and dock pins usable, but hide the compatibility
    # launcher from the application grid. Wayland associates running windows
    # with the canonical desktop filename matching GtkApplication's app ID.
    if [ -f "$LEGACY_DESKTOP_ENTRY" ] &&
       grep -Fxq "TryExec=${bin}" "$LEGACY_DESKTOP_ENTRY"; then
        cp "$DESKTOP_ENTRY" "$LEGACY_DESKTOP_ENTRY"
        printf 'NoDisplay=true\n' >> "$LEGACY_DESKTOP_ENTRY"
    fi
    command -v update-desktop-database >/dev/null 2>&1 &&
        update-desktop-database "$XDG_APPS_DIR" >/dev/null 2>&1 || true
    command -v gtk-update-icon-cache >/dev/null 2>&1 &&
        gtk-update-icon-cache --force --ignore-theme-index "$XDG_ICONS_ROOT" \
            >/dev/null 2>&1 || true
}

desktop_check() {
    ok=yes
    bin=${PREFIX}/bin/labtool48-gtk
    [ -x "$bin" ] || ok=no
    [ -f "$DESKTOP_ENTRY" ] || ok=no
    grep -q "^TryExec=${bin}\$" "$DESKTOP_ENTRY" 2>/dev/null || ok=no
    grep -q "LABTOOL48_INSTALLATION=${CACHE_DIR}" "$DESKTOP_ENTRY" 2>/dev/null || ok=no
    grep -Fxq "StartupWMClass=${DESKTOP_APP_ID}" "$DESKTOP_ENTRY" 2>/dev/null || ok=no
    grep -Fxq "Icon=${DESKTOP_ICON_NAME}" "$DESKTOP_ENTRY" 2>/dev/null || ok=no
    [ -f "${XDG_ICONS_ROOT}/scalable/apps/${DESKTOP_ICON_NAME}.svg" ] || ok=no
    cmp -s "${PREFIX}/share/icons/hicolor/scalable/apps/${DESKTOP_ICON_NAME}.svg" \
        "${XDG_ICONS_ROOT}/scalable/apps/${DESKTOP_ICON_NAME}.svg" || ok=no
    printf '%s' "$ok"
}

do_desktop() {
    desktop_write
    if [ "$(desktop_check)" = yes ]; then
        printf 'desktop OK: ID Wayland/GNOME %s + SVG verificata\n' "$DESKTOP_APP_ID"
        printf '  voce: %s\n' \
            "$DESKTOP_ENTRY"
        printf '  Exec punta a %s con cache %s\n' \
            "${PREFIX}/bin/labtool48-gtk" "$CACHE_DIR"
    else
        die "verifica desktop fallita dopo la scrittura di ${DESKTOP_ENTRY}"
    fi
}

# Provenance of the vendor data (REZ): where did the files we just verified
# come from? Written by "data"; "status" reads it and, when absent, detects
# the pre-existing AppImage layout by its manifest.
data_stamp_file=${CONFIG_DIR}/installed-data.ini

data_stamp_write() {
    installer=$1
    stage=$2
    cache_count=$(rez_names_in "$CACHE_DIR" | wc -l)
    app_count=$(rez_names_in "$APP_DIR" | wc -l)
    mkdir -p "$CONFIG_DIR"
    {
        printf '[VendorData]\n'
        printf 'version=%s\n' "$SUPPORTED_VERSION"
        printf 'installer_sha256=%s\n' "$(sha256_of "$installer")"
        printf 'stage=%s\n' "$stage"
        printf 'data_prefix=%s\n' "$DATA_PREFIX"
        printf 'rez_cache=%d\n' "$cache_count"
        printf 'rez_app=%d\n' "$app_count"
        printf 'installed_at=%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
    } > "$data_stamp_file"
}

data_provenance_line() {
    if [ -f "$data_stamp_file" ]; then
        stage=$(sed -n 's/^stage=//p' "$data_stamp_file")
        when=$(sed -n 's/^installed_at=//p' "$data_stamp_file")
        sha=$(sed -n 's/^installer_sha256=//p' "$data_stamp_file")
        printf 'origine: installer %s... stage %s (%s)\n' \
            "$(printf '%s' "$sha" | cut -c1-12)" "$stage" "$when"
    elif [ -e "${CACHE_DIR}/manifest.lt48" ]; then
        printf 'origine: pre-esistenti (struttura AppImage del vendor, manifest presente)\n'
    else
        printf 'origine: sconosciuta (nessuno stamp, nessun manifest)\n'
    fi
}

do_clean_all() {
    clean_prefix=$(realpath -m -- "$PREFIX")
    clean_home=$(realpath -m -- "$HOME")
    case $clean_prefix in
    "${clean_home}"/*) ;;
    /tmp/*) ;;
    *) die "rifiuto di cancellare il prefix '${PREFIX}' (serve una sottodirectory di HOME o /tmp)" ;;
    esac
    case "${PROJECT_DIR}/" in
    "${clean_prefix}/"*) die "il prefix contiene i sorgenti del progetto: ${PREFIX}" ;;
    esac
    if [ -e "$clean_prefix" ]; then
        [ -x "$clean_prefix/bin/labtool48" ] && [ -x "$clean_prefix/bin/labtool48-gtk" ] ||
            die "il prefix non sembra un'installazione Free48: ${PREFIX}"
    fi
    rm -rf -- "$clean_prefix"
    rm -f "$DESKTOP_ENTRY" \
        "${XDG_ICONS_ROOT}/scalable/apps/${DESKTOP_ICON_NAME}.svg"
    if [ -f "$LEGACY_DESKTOP_ENTRY" ] &&
       grep -Fxq "TryExec=${PREFIX}/bin/labtool48-gtk" "$LEGACY_DESKTOP_ENTRY"; then
        rm -f "$LEGACY_DESKTOP_ENTRY"
    fi
    command -v gtk-update-icon-cache >/dev/null 2>&1 &&
        gtk-update-icon-cache --force --ignore-theme-index "$XDG_ICONS_ROOT" \
            >/dev/null 2>&1 || true
    printf 'clean-all: rimosso %s, voce desktop e icona\n' "$PREFIX"
}

# Register the vendor cache as a Free48 database only for the real (default)
# data prefix; auxiliary prefixes (/tmp tests, alternate roots) must never
# silently become the user's active database.
register_database() {
    if [ "$REG_DB" != yes ]; then
        printf 'database registration skipped for prefix %s\n' "$DATA_PREFIX"
        return 0
    fi
    old_paths=''
    if [ -f "${CONFIG_DIR}/databases.ini" ]; then
        old_paths=$(sed -n 's/^paths=//p' "${CONFIG_DIR}/databases.ini" | head -n 1)
    fi
    case ";${old_paths}" in
    *";${CACHE_DIR};"*) ;;
    *) old_paths="${old_paths}${CACHE_DIR};" ;;
    esac
    mkdir -p "$CONFIG_DIR"
    {
        printf '[Databases]\n'
        printf 'paths=%s\n' "$old_paths"
        printf 'active=%s\n' "$CACHE_DIR"
    } > "${CONFIG_DIR}/databases.ini"
}

build_project() {
    ensure_packages
    cmake -S "$PROJECT_DIR" -B "$BUILD_DIR" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$PREFIX" \
        -DCMAKE_INSTALL_LIBDIR=lib
    cmake --build "$BUILD_DIR" -j "$(nproc)"
}

do_install_binary() {
    install_log=$(mktemp "${TMPDIR:-/tmp}/labtool-install.XXXXXX")
    rc=0
    case "$PREFIX" in
    "${HOME}"/*|/tmp/*)
        if cmake --install "$BUILD_DIR" --prefix "$PREFIX" \
                --component Unspecified > "$install_log" 2>&1; then :; else rc=$?; fi
        ;;
    *)
        if sudo cmake --install "$BUILD_DIR" --prefix "$PREFIX" \
                --component Unspecified > "$install_log" 2>&1; then :; else rc=$?; fi
        [ $rc -eq 0 ] && sudo ldconfig || true
        ;;
    esac
    if [ $rc -eq 0 ]; then
        # Print only what actually changed; the dozens of "Up-to-date" lines
        # carry no information.
        grep -v '^-- Up-to-date' "$install_log" || true
    else
        cat "$install_log"
    fi
    rm -f "$install_log"
    [ $rc -eq 0 ] || die "installazione binario fallita (rc=$rc)"
    "${PREFIX}/bin/labtool48" version --json
}

rez_names_in() {
    [ -d "$1" ] || return 0
    ( cd "$1" && ls -1 *.rez 2>/dev/null | sort )
}


detect_stage_dir() {
    if [ -n "$STAGE_DIR" ]; then
        [ -d "$STAGE_DIR" ] || return 1
        printf '%s\n' "$STAGE_DIR"
        return 0
    fi
    oldIFS=$IFS
    IFS=:
    search=${LT48_STAGE_DIRS:-$HOME/labtool48/wine-lb48/app:$HOME/.wine/drive_c/Program Files/LabTool-48UXP:$HOME/.wine/drive_c/Program Files (x86)/LabTool-48UXP:${DATA_PREFIX}/current/usr/share/labtool48/app}
    for cand in $search; do
        if [ -d "$cand" ] && [ -f "${cand}/dev48uxp.rez" ]; then
            printf '%s\n' "$cand"
            break
        fi
    done
    IFS=$oldIFS
}

report_data_status() {
    DATA_OK=no
    cache_count=0
    app_count=0
    [ -d "$CACHE_DIR" ] && cache_count=$(rez_names_in "$CACHE_DIR" | wc -l) || cache_count=0
    [ -d "$APP_DIR" ] && app_count=$(rez_names_in "$APP_DIR" | wc -l) || app_count=0
    have_dev=no
    if [ -f "$CACHE_DIR/dev48uxp.rez" ] && [ -f "$APP_DIR/dev48uxp.rez" ]; then
        have_dev=yes
    fi
    if [ "$have_dev" = yes ] && [ "$app_count" -ge 46 ] && [ "$cache_count" -ge 46 ] &&
       [ -f "$CACHE_DIR/idle-fpga.bin" ] && [ -f "$CACHE_DIR/manifest.lt48" ]; then
        printf 'vendor data: %d REZ cache + %d REZ app in %s (Auto-ID OK)\n' \
            "$cache_count" "$app_count" "$DATA_PREFIX"
        DATA_OK=yes
        return 0
    fi
    printf 'vendor data: INCOMPLETO — REZ cache=%d app=%d, dev48uxp.rez=%s\n' \
        "$cache_count" "$app_count" "$have_dev"
    printf '  Per i database REZ di Auto-ID: metti l'"'"'installer 14.40 con il\n'
    printf '  nome LT48UXP_1440_WIN10.exe nella directory install/ e riesegui.\n'
    return 0
}

# After "install": if REZ are missing but the installer exe is already in
# install/ and a staged tree was auto-detected, offer to finish now.
# Interactive only; non-interactive runs keep the "put the exe and rerun"
# message as-is.
maybe_auto_data() {
    if [ "$DATA_OK" = yes ] || [ "$apply" != yes ] || ! is_interactive; then
        return 0
    fi
    exe_candidate=$SETUP_EXE
    if [ -z "$exe_candidate" ]; then
    for candidate in "${SCRIPT_DIR}"/*.[eE][xX][eE]; do
        [ -f "$candidate" ] || continue
        if [ -n "$exe_candidate" ]; then
            return 0
        fi
        exe_candidate=$candidate
    done
    fi
    if [ -z "$exe_candidate" ]; then
        return 0
    fi
    printf '\nI database REZ per Auto-ID mancano, ma posso estrarli ora da:\n'
    printf '  installer: %s\n' "$exe_candidate"
    printf 'Estraggo e installo i dati vendor? [Y/n] '
    IFS= read -r answer || return 0
    case $answer in
    ''|y|Y|s|S|si|Si|SI|yes|Yes|ok|OK) ;;
    *)
        printf 'Va bene: quando vuoi, ridai questo comando.\n'
        return 0
        ;;
    esac
    do_data "$exe_candidate" "" yes
    register_database
    report_data_status
}

# One REZ by name in a directory: 0 when the md5 matches the installer media
# map (when an installer is available) and thus the copy is confirmed.
verify_one_rez() {
    installer=$1
    dir=$2
    name=$3
    file=${dir}/${name}
    [ -f "$file" ] || return 1
    if [ -n "$installer" ] && [ -x "${MICROSHIT_DIR}/istool" ]; then
        "$MICROSHIT_DIR/istool" has-md5 "$installer" "$(md5_of "$file")" \
            >/dev/null 2>&1 || return 1
    else
        return 1
    fi
    return 0
}

# Post-copy confirmation: after "data", count the installed REZ and re-check
# them against the installer media map, then say so explicitly.
confirm_data_copy() {
    installer=${1:-}
    rez_cache=$(rez_names_in "$CACHE_DIR" | wc -l)
    rez_app=$(rez_names_in "$APP_DIR" | wc -l)
    if [ "$rez_cache" -eq 0 ]; then
        printf 'conferma copia: NESSUN REZ in %s\n' "$CACHE_DIR"
        return 1
    fi
    if [ -n "$installer" ]; then
        verified=0
        for name in $(rez_names_in "$CACHE_DIR"); do
            if verify_one_rez "$installer" "$CACHE_DIR" "$name" \
                && verify_one_rez "$installer" "$APP_DIR" "$name"; then
                verified=$((verified + 1))
            fi
        done
        printf 'conferma copia: %d/%d REZ installati e verificati md5 contro la\n' \
            "$verified" "$rez_cache"
        printf 'mappa media dell'"'"'installer (cache e app)\n'
        [ "$verified" -eq "$rez_cache" ] && [ "$rez_cache" -ge 46 ] ||
            die "verifica REZ installati fallita: cache ${rez_cache}, verificati ${verified}"
    else
        die "serve l'installer per verificare la copia dei REZ"
    fi
    if [ -f "${CACHE_DIR}/dev48uxp.rez" ] && [ -f "${CACHE_DIR}/idle-fpga.bin" ]; then
        printf 'Auto-ID pronto: dev48uxp.rez + idle-fpga.bin presenti nella cache\n'
    else
        die "cache incompleta per Auto-ID (manca dev48uxp.rez o idle-fpga.bin)"
    fi
    return 0
}

apply=yes
register_db=auto
action=install
while [ $# -gt 0 ]; do
    case $1 in
    build|install|data|verify-data|all|status|clean-all|help|-h|--help)
        action=$1
        shift
        ;;
    --exe)
        [ $# -ge 2 ] || die "--exe richiede un percorso"
        SETUP_EXE=$2
        shift 2
        ;;
    --stage)
        [ $# -ge 2 ] || die "--stage richiede un percorso"
        STAGE_DIR=$2
        shift 2
        ;;
    --no-apply)
        apply=no
        shift
        ;;
    --register-db)
        register_db=always
        shift
        ;;
    --clean-all)
        action=clean-all
        shift
        ;;
    *)
        die "unknown option: $1"
        ;;
    esac
done
REG_DB=no
if [ "$register_db" = always ] || [ "$DATA_PREFIX" = /opt/labtool48 ] ||
   [ "$DATA_PREFIX" = "${HOME}/.local/share/labtool48" ]; then REG_DB=yes; fi

case $action in
help|-h|--help) usage ;;
build)
    build_project
    printf 'build OK: %s\n' "$BUILD_DIR"
    ;;
install)
    build_project
    do_install_binary
    do_desktop
    report_data_status
    maybe_auto_data
    ;;
data|verify-data)
    case $action in verify-data) apply=no ;; esac
    installer=$(resolve_installer)
    stage=$(find_stage_dir)
    do_data "$installer" "$stage" "$apply"
    if [ "$apply" = yes ]; then
        register_database
        report_data_status
    fi
    ;;
all)
    installer=$(resolve_installer)
    stage=$(find_stage_dir)
    build_project
    do_install_binary
    do_desktop
    do_data "$installer" "$stage" "$apply"
    if [ "$apply" = yes ]; then register_database; fi
    report_data_status
    ;;
status)
    if [ "$(desktop_check)" = yes ]; then
        printf 'desktop OK: voce %s + icona hicolor\n' "$DESKTOP_ENTRY"
    else
        printf 'desktop: MANCANTE — ridai "%s install" per ricrearla\n' "$0"
    fi
    report_data_status
    printf '%s\n' "$(data_provenance_line)"
    ;;
clean-all)
    do_clean_all
    ;;
esac
