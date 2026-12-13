# File System Module

A command-line tool written in C for **Linux** that inspects directories and reads a custom binary file format called **SF** ("section file"). It uses only POSIX system calls (`open`, `read`, `lseek`, `stat`, `opendir`) and no parsing libraries.

Built for the Operating Systems course at the Technical University of Cluj-Napoca (assignment 1). The original version passed all of the course's automated tests (65/65 points). This version also fixes several robustness bugs I found later with AddressSanitizer: a file descriptor leak in `findall`, a path buffer overflow in `list` and `findall`, and a crash when `findall` is run without arguments.

## What it does

| Command | What it does |
|---|---|
| `variant` | Prints the assignment's variant ID |
| `list` | Lists the contents of a directory, optionally recursively and filtered by size or permissions |
| `parse` | Checks whether a file is a valid SF file and prints its header information |
| `extract` | Prints one line of one section of an SF file, read in reverse |
| `findall` | Searches a directory tree for SF files that contain a section with exactly 15 lines |

## The SF format

An SF file has a **body** followed by a **header**. The header sits at the *end* of the file, so the program starts reading from the last bytes and works backwards.

```
+---------------------------+
| BODY                      |  text sections, possibly with gaps between them
+---------------------------+
| HEADER                    |  version, number of sections,
|                           |  one entry per section (name, type, offset, size),
|                           |  header size, magic string "pG"
+---------------------------+
```

`parse` checks the magic string, the version range, the number of sections and each section's type, and reports which check failed. Each line inside a section is stored reversed, so `extract` flips it back before printing.

## Requirements

- **Linux** (developed and tested on Linux with GCC)
- `gcc`

The code relies on Linux/POSIX interfaces (`lstat`, `opendir`, `PATH_MAX` and others) and assumes a little-endian machine, because header fields are read directly into integers. It does not build natively on Windows. If you are on Windows, use [WSL](https://learn.microsoft.com/windows/wsl/).

## Build and run

```bash
gcc -Wall -Wextra -o fsm file_system_module.c
```

### Usage

```bash
./fsm variant
./fsm list path=<dir> [recursive] [size_greater=<bytes>] [has_perm_execute]
./fsm parse path=<file>
./fsm extract path=<file> section=<n> line=<n>
./fsm findall path=<dir>
```

Arguments can be given in any order.

### Example output

For an SF file with two sections:

```console
$ ./fsm parse path=example.sf
SUCCESS
version=48
nr_sections=2
section1: greeting 17 90
section2: fifteen 39 215

$ ./fsm extract path=example.sf section=1 line=1
SUCCESS
hello from the File System Module

$ ./fsm list path=. recursive size_greater=100
SUCCESS
./example.sf

$ ./fsm list path=nope
ERROR
 invalid directory path
```

## How it works

- **Header from the end.** `lseek(fd, -4, SEEK_END)` reads the header size, which gives the header's start. Every field is then read at a fixed offset from there.
- **Listing.** `list` walks directories with `opendir`/`readdir` and uses `lstat`, so symbolic links are not followed. With `recursive` it calls itself on each subdirectory. If both filters are given, an entry that matches either one is listed.
- **Reading a line.** `extract` jumps to the section's offset, scans for newline bytes to find line *N*, reads it in 1 KB chunks into a buffer that doubles in size when it fills up, and reverses it in place before printing.
- **Searching.** `findall` visits every file in the tree, validates it with the same checks as `parse`, then counts the lines in each section.

### Exit codes

| Code | Meaning |
|---|---|
| `2` | The path does not exist |
| `3` | The path is not a directory |
| `4` | An invalid file, section or line, or a read error |

## Notes

- Paths longer than the system limit (`PATH_MAX`, 4096 on Linux) are skipped.
- `list` prints entries in the order the file system returns them, with no sorting.
