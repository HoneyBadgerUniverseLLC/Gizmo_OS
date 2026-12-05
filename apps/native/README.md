# Native application starter set

| Binary | Purpose | Controls |
| --- | --- | --- |
| CATALOG.BIN | Application catalog | Returns automatically |
| HEX.BIN | Convert one hexadecimal digit to four binary digits | 0–9, A–F, Esc |
| NIM.BIN | Take-away game against the computer | 1–3, Esc |
| NOTES.BIN | Temporary console scratchpad, 80 characters per line | Type, Backspace, Enter, Esc |
| HELLO.BIN | SDK demonstration | Returns automatically |

These are trusted native 65C02 programs, not GPK containers. The loader
firmware must support `run NAME.BIN`. No filesystem writes, graphics
service or network access are required. The scratchpad does not save to
disk; Esc echoes the current line before returning.

Build with `sh sdk/build-native-apps.sh`. Use the package tool's
`export-raw` command to export each package to an empty local directory.
Copy the BIN files to the root of the identified FAT drive only with owner
approval; never overwrite an existing file without checking. No physical
qualification has been performed for this set.
