#!/bin/bash

# pio-utils.sh - Utility functions for PlatformIO ESP32 development
# Usage:
#   source pio-utils.sh
#   pu 0              # Upload to /dev/ttyUSB0
#   pm 2              # Monitor /dev/ttyUSB2
#   pum 0             # Upload and Monitor /dev/ttyUSB0

# --- Core Logic Functions ---

# Resolve a device name to a path. On macOS USB serial devices are /dev/cu.*, so
# "ttyUSB0" is looked up as /dev/cu.usbserial* first; on Linux it is /dev/ttyUSB0.
_gary_port() {
    local name=$1
    if [[ "$(uname)" == "Darwin" && "$name" =~ ^ttyUSB([0-9]+)$ ]]; then
        local n=${BASH_REMATCH[1]}
        local found
        found=$(ls /dev/cu.usbserial* /dev/cu.SLAB_USBtoUART* /dev/cu.wchusbserial* 2>/dev/null | sed -n "$((n+1))p")
        [[ -n "$found" ]] && { echo "$found"; return; }
    fi
    if [[ "$(uname)" == "Darwin" && "$name" =~ ^ttyACM([0-9]+)$ ]]; then
        local n=${BASH_REMATCH[1]}
        local found
        found=$(ls /dev/cu.usbmodem* 2>/dev/null | sed -n "$((n+1))p")
        [[ -n "$found" ]] && { echo "$found"; return; }
    fi
    echo "/dev/${name}"
}

# Function to upload to a specific device
pio-upload() {
    local port_num=$1
    local port
    port="$(_gary_port "$port_num")"
    local pio_env_arg=""

    if [[ ! -e "$port" ]]; then
        echo "Error: $port does not exist"
        return 1
    fi

    if [[ -f "platformio.ini" ]]; then
        # Extract environment names from platformio.ini (e.g., [env:name])
        local environments=($(grep '^\s*\[env:.*\]' platformio.ini | sed -e 's/^\s*\[env:\(.*\)\]/\1/'))
        
        if [ ${#environments[@]} -gt 1 ]; then
            echo "Multiple environments found. Please choose one to upload:"
            # PS3 is the prompt string for the select command
            PS3="Select environment: "
            select selected_env in "${environments[@]}"; do
                if [[ -n "$selected_env" ]]; then
                    pio_env_arg="-e $selected_env"
                    break
                else
                    echo "Invalid selection. Please try again."
                fi
            done
        elif [ ${#environments[@]} -eq 1 ]; then
            # If only one environment exists, use it automatically
            pio_env_arg="-e ${environments[0]}"
        fi
    else
        echo "Warning: platformio.ini not found. Attempting default upload."
    fi

    echo "Uploading to $port..."
    pio run $pio_env_arg -t upload --upload-port "$port"
}

# Function to open serial monitor
pio-monitor() {
    local port_num=$1
    local baud_rate=${2:-115200} # Default baud rate
    local port
    port="$(_gary_port "$port_num")"
    
    if [[ ! -e "$port" ]]; then
        echo "Error: $port does not exist"
        return 1
    fi
    
    echo "Opening serial monitor on $port at $baud_rate baud..."
    pio device monitor --port "$port" --baud "$baud_rate"
}

# Function to upload and then open monitor
pio-upload-monitor() {
    local port_num=$1
    local baud_rate=${2:-115200}
    pio-upload "$port_num" && pio-monitor "$port_num" "$baud_rate"
}

# --- New Shorthand Functions (pm 0, pu 2, etc.) ---

# Helper to resolve port names (defaults to ttyUSB if only a number is provided)
_resolve_pio_port() {
    if [[ "$1" =~ ^[0-9]+$ ]]; then
        echo "ttyUSB$1"
    else
        echo "$1"
    fi
}

# Shorthand for USB devices
pu() {
    pio-upload "$(_resolve_pio_port "$1")"
}

pm() {
    pio-monitor "$(_resolve_pio_port "$1")" "$2"
}

pum() {
    pio-upload-monitor "$(_resolve_pio_port "$1")" "$2"
}

# Shorthand for ACM devices
pua() { pio-upload "ttyACM$1"; }
pma() { pio-monitor "ttyACM$1" "$2"; }
puma() { pio-upload-monitor "ttyACM$1" "$2"; }

# --- Existing Aliases (Legacy Support) ---

alias pu0="pu 0"
alias pu1="pu 1"
alias pm0="pm 0"
alias pm1="pm 1"
alias pum0="pum 0"
alias pum1="pum 1"

alias pua0="pua 0"
alias pua1="pua 1"
alias pma0="pma 0"
alias pma1="pma 1"
alias puma0="puma 0"
alias puma1="puma 1"

alias pls="echo 'Available USB devices:'; ls -l /dev/ttyACM* /dev/ttyUSB* /dev/cu.usb* /dev/cu.SLAB* /dev/cu.wch* 2>/dev/null"

# --- Initialization Message ---

echo "PlatformIO utilities loaded:"
echo "  Format: <cmd> <index> (e.g., pm 0, pu 2)"
echo "  pu  [n]      - Upload to ttyUSB[n]"
echo "  pm  [n] [b]  - Monitor ttyUSB[n] at baud [b]"
echo "  pum [n] [b]  - Upload + Monitor ttyUSB[n]"
echo "  pua/pma/puma - Same as above but for ttyACM"
echo "  pls          - List devices"
echo "  (Legacy aliases pu0, pm0, etc. still active)"