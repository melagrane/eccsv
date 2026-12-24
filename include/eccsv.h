#ifndef ECCSV_H
#define ECCSV_H
#ifdef __cplusplus
extern "C" {
#endif

/**
 * If this flag is enabled, the reader will treat the single quote (0x27) as the character
 * that introduces and closes quoted cells.
 *
 * @remark Double quotes (0x22) will be treated as normal characters if this flag is enabled.
 */
#define CSV_USE_SINGLE_QUOTES                           (1 << 1)
/**
 * If this flag is enabled, the reader will report an error when an empty cell (,,) is encountered.
 *
 * @remark This includes empty quoted cells (,"",)
 */
#define CSV_REJECT_EMPTY_CELLS                          (1 << 2)
/**
 * If this flag is enabled, the reader will report an error when a row that doesn't
 * match the size of the first row is encountered.
 */
#define CSV_REJECT_UNEVEN_ROWS                          (1 << 3)
/**
 * If this flag is enabled, the reader will treat the semicolon (0x3B) as the character that
 * separates one cell from another.
 *
 * @remark Commas (0x2C) will be treated as normal characters if this flag is enabled.
 */
#define CSV_USE_SEMICOLON_SEPARATOR                     (1 << 4)
/**
 * If this flag is enabled, the reader will detect and strip the BOM (Byte Order Mark)
 * from the first cell.
 */
#define CSV_STRIP_BOM                                   (1 << 5)
/**
 * If this flag is enabled, the reader will treat quotes inside of an unquoted cell
 * as part of the text instead of reporting an error.
 */
#define CSV_ALLOW_QUOTES_IN_UNQUOTED_CELL               (1 << 6)
/**
 * If this flag is enabled, control characters (0x0-0x1F) will be read as characters
 * inside cells instead of causing the reader to report an error.
 *
 * @remark CR (0x0D) and LF (0x0A) are unaffected by this flag since the reader already treats
 * them differently from other control characters
 * @remark NUL (0x0) will cause the reader to report an error even if this flag is enabled
 */
#define CSV_ALLOW_CONTROL_CHARACTERS                    (1 << 7)
/**
 * If this flag is enabled, the reader will skip empty rows
 */
#define CSV_SKIP_EMPTY_ROWS                             (1 << 8)
/**
 * If this flag is enabled, the reader will strip leading and trailing whitespace (0x20)
 * from each cell.
 *
 * @remark Whitespace inside of a quoted entry will not be stripped
 * @remark Whitespace after a quoted entry will be stripped instead of causing
 * the reader to report an error
 */
#define CSV_STRIP_WHITESPACE                            (1 << 9)

// No error has been reported.
#define CSV_ERR_NONE                                    0
// The reader tried to allocate memory through libc or the custom allocator, but NULL was returned.
#define CSV_ERR_ALLOC                                   1
// The reader tried to read from a file or a stream, but an error was returned.
#define CSV_ERR_IO                                      2
// The reader found text after a closing quote.
#define CSV_ERR_UNEXPECTED_TEXT                         3
// The reader encountered a control character other than CR or LF.
#define CSV_ERR_ILLEGAL_CHAR                            4
// The reader encountered quotes inside of a cell that didn't start with quotes.
#define CSV_ERR_QUOTES_IN_UNQUOTED_CELL                 5
// The reader encountered a row that didn't match the size of the others.
#define CSV_ERR_UNEVEN_ROW                              6
// The reader encountered an EOF while quotes were open
#define CSV_ERR_UNCLOSED_QUOTES                         7
// The reader encountered an empty cell (only with CSV_REJECT_EMPTY_CELLS flag)
#define CSV_ERR_EMPTY_CELL                              8
// The reader encountered quotes outside of a quoted entry
#define CSV_ERR_UNEXPECTED_QUOTES                       9

// False. This will always be 0.
#define CSV_FALSE                                       0
// True. This will always be 1.
#define CSV_TRUE                                        1

#include <stdint.h>
#include <stddef.h>

/**
 * @short A boolean value
 * @remark This is preferred over _Bool for the API because the layout of _Bool isn't specified
 */
typedef int32_t CSV_Bool;
/**
 * @short An error code
 * @remark This should match one of the CSV_ERR_* macros
 * @remark This is preferred over an enum for the API because the layout of enums isn't specified
 */
typedef uint32_t CSV_ErrorCode;
/**
 * @short A reader that reads csv data row by row (opaque handle)
 */
typedef struct sCSV_Reader CSV_Reader;

/**
 * @short A struct that represents a row from a CSV_Reader
 */
typedef struct sCSV_Row {
    // The row's number (starts from zero)
    int64_t num;
    // The number of cells the row has
    size_t len;
    // don't touch this.
    void* internal;
} CSV_Row;

/**
 * @short A structure that represents a custom input stream
 * @remark All function pointers must be set in order for it to be valid
 */
typedef struct sCSV_InStream {
    /**
     * @short A pointer that will be passed to the stream functions
     */
    void* userdata;
    /**
     * @short Reads and consumes the next character from this stream
     * @param userdata The pointer provided by the user
     * @return A value from 0x0 to 0xFF, or -1 in case of error
     */
    int(*read_char)(void* userdata);

    /**
     * @short Checks for an error in this stream
     * @param userdata The pointer provided by the user
     * @return 0 if no error has occurred, nonzero if an error has occurred
     */
    int(*is_error)(void* userdata);

    /**
     * @short Checks whether the stream reached EOF
     * @param userdata The pointer provided by the user
     * @return 0 if the stream hasn't reached EOF, nonzero if it has
     */
    int(*is_eof)(void* userdata);

    /**
     * @short Reads the stream's current offset
     * @param userdata The pointer provided by the user
     * @return The stream's current offset (it's only used for debugging)
     */
    int64_t(*offset)(void* userdata);

    /**
     * @short Closes the stream
     * @param userdata The pointer provided by the user
     * @remark This is called when CSV_CloseReader is called
     */
    void(*close)(void* userdata);
} CSV_InStream;

/**
 * @short A structure that represents a custom allocator
 * @remrk All function pointers must be set in order for it to be valid
 */
typedef struct sCSV_Allocator {
    void* userdata;
    void*(*a_malloc)(void* userdata, size_t size);
    void(*a_free)(void* userdata, void* buf);
    void*(*a_realloc)(void* userdata, void* buf, size_t size);
    void*(*a_calloc)(void* userdata, size_t count, size_t size);
} CSV_Allocator;

/**
 * @short Creates a csv reader from a file
 * @param path The path to the csv file
 * @param flags The flags that specify the reader's behaviour (0 is the default)
 * @return An opaque handle to a reader that can be read with CSV_NextRow, NULL if
 * the file couldn't be opened or no memory could be allocated
 * @remark The returned reader must be closed with CSV_CloseReader once you're done with it
 */
CSV_Reader* CSV_ReadFile(const char* path, uint32_t flags);

/**
 * @short Creates a csv reader from a file using a custom allocator
 * @param path The path to the csv file
 * @param flags The flags that specify the reader's behaviour (0 is the default)
 * @param alloc A pointer to an allocator interface
 * @return An opaque handle to a reader that can be read with CSV_NextRow, NULL if
 * the file couldn't be opened, no memory could be allocated or the allocator was invalid
 * @remark If alloc is NULL, the libc allocator will be used
 * @remark The returned reader must be closed with CSV_CloseReader once you're done with it
 */
CSV_Reader* CSV_ReadFileWithAlloc(const char* path, uint32_t flags, CSV_Allocator* alloc);
/**
 * @short Creates a csv reader from a custom stream
 * @param stream A pointer to an input stream interface
 * @param flags The flags that specify the reader's behaviour (0 is the default)
 * @return An opaque handle to a reader that can be read with CSV_NextRow, NULL if
 * the stream was invalid or no memory could be allocated
 * @remark The returned reader must be closed with CSV_CloseReader once you're done with it
 */
CSV_Reader* CSV_ReadStream(CSV_InStream* stream, uint32_t flags);

/**
 * @short Creates a csv reader from a custom stream using a custom allocator
 * @param stream A pointer to an input stream interface
 * @param flags The flags that specify the reader's behaviour (0 is the default)
 * @param alloc A pointer to an allocator interface
 * @return An opaque handle to a reader that can be read with CSV_NextRow, NULL if
 * the stream was invalid or no memory could be allocated or the allocator was invalid
 * @remark If alloc is NULL, the libc allocator will be used
 * @remark The returned reader must be closed with CSV_CloseReader once you're done with it
 */
CSV_Reader* CSV_ReadStreamWithAlloc(CSV_InStream* stream, uint32_t flags, CSV_Allocator* alloc);

/**
 * @short Reads the next row of a csv file
 * @param reader The csv reader
 * @param out A pointer to an uninitialized CSV_Row that will be written to
 * @return CSV_TRUE (1) if a line has been read, CSV_FALSE (0) if there was no line to read or
 * an error happened (use CSV_GetError for the error code)
 * @remark If CSV_FALSE is returned, you should avoid reading from out entirely.
 * @remark Use CSV_GetCell and CSV_GetCellLen to read from the row, you will only be able
 * to do so until the next call to CSV_NextRow with this reader
 */
CSV_Bool CSV_NextRow(CSV_Reader* reader, CSV_Row* out);

/**
 * @short Reads the value of a cell as a null terminated string
 * @param row The row where the cell is
 * @param idx The index of the cell inside the row (zero indexed)
 * @return A null terminated string representing the value of the cell,
 * NULL if the cell doesn't exist or the row has been invalidated
 * @remark The string mustn't be freed, and is invalidated on the next call to CSV_NextRow with the same reader
 */
const char* CSV_GetCell(const CSV_Row* row, size_t idx);

/**
 * @short Reads the length of a cell
 * @param row The row where the cell is
 * @param idx The index of the cell inside the row (zero indexed)
 * @return The length of the specified cell in bytes, excluding the null terminator,
 * 0 if the cell doesn't exist or the row has been invalidated
 */
size_t CSV_GetCellLen(const CSV_Row* row, size_t idx);

/**
 * @short Reads the reader's current row number
 * @param reader The csv reader
 * @return The number of the last row that the reader has successfully read (zero indexed)
 */
int64_t CSV_GetReaderRowNumber(const CSV_Reader* reader);

/**
 * @short Reads the reader's current line number
 * @param reader The csv reader
 * @return The line the reader is currently reading
 * @remark This can is different from the row number because it's one-indexed and refers to the lines in a file
 */
uint64_t CSV_GetReaderLine(const CSV_Reader* reader);

/**
 * @short Reads the reader's current offset
 * @param reader The csv reader
 * @return The current file offset of the reader
 */
int64_t CSV_GetReaderOffset(const CSV_Reader* reader);

/**
 * @short Closes a csv reader
 * @param reader The reader to close
 */
void CSV_CloseReader(CSV_Reader* reader);

/**
 * @short Reads a reader's error code
 * @param reader The csv reader
 * @return An error code that should match one of the CSV_ERR_* macros
 */
CSV_ErrorCode CSV_GetError(const CSV_Reader* reader);

/**
 * @short Reads the line where a reader's last error occcurred
 * @param reader The csv reader
 * @return The line where the last error occurred (0 if no error)
 */
uint64_t CSV_GetErrorLine(const CSV_Reader* reader);

/**
 * @short Reads the file offset where a reader's last error occurred
 * @param reader The csv reader
 * @return The file offset where the last error occurred (-1 if no error)
 */
int64_t CSV_GetErrorOffset(const CSV_Reader* reader);

/**
 * @short Translates an error code into a short description
 * @param error The error code
 * @return A pointer to a null terminated string that describes the error
 * @remark The returned string is never NULL and mustn't be freed
 */
const char* CSV_ErrorToStr(CSV_ErrorCode error);

#ifdef __cplusplus
}
#endif
#endif
