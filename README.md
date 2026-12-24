# eccsv

A small C library for reading csv files

* [Features](#features)
* [Installation](#installation)
* [Basic example](#basic-example)
* [Flags](#flags)
* [API reference](#api-reference)

## Features
* Row by row reader
* Error codes and descriptions alongside position information
* RFC 4180 behavior by default with several options to support non-standard files
* Custom stream and/or allocator support
* 

## Installation

See [INSTALL.md](INSTALL.md).

## Basic example

```c
#include <stdio.h>
#include <eccsv.h>

int main(void) {
    CSV_Reader* csv = CSV_ReadFile("data.csv", 0x0);
    if (csv == NULL) {
        fprintf(stderr, "reader creation for data.csv failed\n");
        return 1;
    }

    CSV_Row row;
    while (CSV_NextRow(csv, &row)) {
        const char* cell;
        for (size_t i = 0; (cell = CSV_GetCell(&row, i)) != NULL; i++) {
            printf("[%s]", cell);
        }
        printf("\n");
   }

    CSV_ErrorCode error = CSV_GetError(csv);
    if (error != CSV_ERR_NONE) {
        fprintf(stderr, "Error: %s\n", CSV_ErrorToStr(error));
    }

    CSV_CloseReader(reader);
    return error == CSV_ERR_NONE ? 0 : 1;
}
```
## Flags

Combine with `|`. Pass `0` for the default behavior.

| Flag | Effect |
| --- | --- |
| `CSV_USE_SINGLE_QUOTES` | Use `'` as the quote character. `"` becomes a normal character. |
| `CSV_USE_SEMICOLON_SEPARATOR` | Use `;` as the separator. `,` becomes a normal character. |
| `CSV_STRIP_BOM` | Strip the byte order mark from the first cell. |
| `CSV_STRIP_WHITESPACE` | Strip leading and trailing spaces (0x20) from cells. Spaces inside quotes are kept, and spaces after a closing quote are not an error. |
| `CSV_SKIP_EMPTY_ROWS` | Skip empty rows. |
| `CSV_REJECT_EMPTY_CELLS` | Report an error on an empty cell, including `""`. |
| `CSV_REJECT_UNEVEN_ROWS` | Report an error if a row's size differs from the first row's. |
| `CSV_ALLOW_QUOTES_IN_UNQUOTED_CELL` | Treat quotes inside an unquoted cell as text. |
| `CSV_ALLOW_CONTROL_CHARACTERS` | Accept control characters inside cells. NUL is still an error, and CR and LF are not affected. |

## API reference

The full documentation is in the comments of [`eccsv.h`](include/eccsv.h).