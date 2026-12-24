#define _FILE_OFFSET_BITS 64
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include "eccsv.h"

typedef enum eCellState {
    CELL_START,
    CELL_UNQUOTED,
    CELL_QUOTED,
    CELL_QUOTE_SEEN,
    CELL_QUOTES_CLOSED
} CellState;

typedef struct sLineBuf {
    char* buf;
    size_t len;
    size_t cap;
} LineBuf;

typedef struct sCellInfo {
    size_t offset;
    size_t len;
} CellInfo;

typedef struct sInternalRow {
    int64_t num;
    size_t len;
    size_t cap;
    LineBuf line;
    CellInfo* cells;
} InternalRow;

struct sCSV_Reader {
    CSV_Allocator alloc;
    CSV_InStream input;
    uint32_t flags;
    int saved_ch;
    uint64_t line;
    uint64_t err_line;
    int64_t err_offset;
    InternalRow irow;
    CSV_ErrorCode err_code;
    int64_t good_row_num;
};

static CSV_Reader* reader_new(uint32_t flags, CSV_Allocator* alloc);

static int reader_nextch(CSV_Reader* reader);

static int has_flag(const CSV_Reader* reader, uint32_t flag);

static int set_error(CSV_Reader* reader, CSV_ErrorCode error);
static CSV_Bool set_error_bool(CSV_Reader* reader, CSV_ErrorCode error);

static int linebuf_init(LineBuf* line, CSV_Allocator* alloc);
static int linebuf_append(LineBuf* line, const char* data, size_t data_size, CSV_Allocator* alloc);
static void linebuf_free(LineBuf* line, CSV_Allocator* alloc);

static int irow_init(InternalRow* row, CSV_Allocator* alloc);
static int irow_push(InternalRow* row, size_t cell_offset, size_t cell_len, CSV_Allocator* alloc);
static void irow_free(InternalRow* row, CSV_Allocator* alloc);

static CSV_Bool validate_allocator(const CSV_Allocator* alloc);
static CSV_Bool validate_stream(const CSV_InStream* stream);

static void* csv_malloc(CSV_Allocator* alloc, size_t size);
static void csv_free(CSV_Allocator* alloc, void* buf);
static void* csv_realloc(CSV_Allocator* alloc, void* buf, size_t size);
static void* csv_calloc(CSV_Allocator* alloc, size_t count, size_t size);

static int fgetc_wrapper(void* file);
static int ferror_wrapper(void* file);
static int feof_wrapper(void* file);
static int64_t ftell_wrapper(void* file);
static void fclose_wrapper(void* file);

static void* malloc_wrapper(void* unused, size_t size);
static void free_wrapper(void* unused, void* buf);
static void* realloc_wrapper(void* unused, void* buf, size_t size);
static void* calloc_wrapper(void* unused, size_t count, size_t size);

static const CSV_InStream c_file_stream = {
    .userdata = NULL,
    .read_char = fgetc_wrapper,
    .is_error = ferror_wrapper,
    .is_eof = feof_wrapper,
    .offset = ftell_wrapper,
    .close = fclose_wrapper
};

static const CSV_Allocator libc_allocator = {
    .userdata = NULL,
    .a_malloc = malloc_wrapper,
    .a_free = free_wrapper,
    .a_realloc = realloc_wrapper,
    .a_calloc = calloc_wrapper
};

CSV_Reader* CSV_ReadFile(const char* path, uint32_t flags) {
    return CSV_ReadFileWithAlloc(path, flags, NULL);
}

CSV_Reader* CSV_ReadFileWithAlloc(const char* path, uint32_t flags, CSV_Allocator* alloc) {
    if (!path) return NULL;
    if (alloc && !validate_allocator(alloc)) return NULL;

    CSV_Allocator actual_alloc = alloc ? *alloc : libc_allocator;

    CSV_Reader* reader = reader_new(flags, alloc);
    if (!reader) return NULL;

    // no point in adding the text read mode's overhead when we'll have to treat the file as a generic stream
    FILE* file = fopen(path, "rb");
    if (!file) {
        irow_free(&reader->irow, &reader->alloc);
        csv_free(&actual_alloc, reader);
        return NULL;
    }

    reader->input = c_file_stream;
    reader->input.userdata = file;
    return reader;
}

CSV_Reader* CSV_ReadStream(CSV_InStream* stream, uint32_t flags) {
    return CSV_ReadStreamWithAlloc(stream, flags, NULL);
}

CSV_Reader* CSV_ReadStreamWithAlloc(CSV_InStream* stream, uint32_t flags, CSV_Allocator* alloc) {
    if (!stream) return NULL;
    if (alloc && !validate_allocator(alloc)) return NULL;
    if (!validate_stream(stream)) return NULL;

    CSV_Reader* reader = reader_new(flags, alloc);
    if (!reader) return NULL;

    reader->input = *stream;
    return reader;
}

CSV_Bool CSV_NextRow(CSV_Reader* reader, CSV_Row* out) {
    if (reader->err_code != CSV_ERR_NONE) return CSV_FALSE;

    InternalRow* row = &reader->irow;
    const char quote = (reader->flags & CSV_USE_SINGLE_QUOTES) ? '\'' : '"';
    const char sep = (reader->flags & CSV_USE_SEMICOLON_SEPARATOR) ? ';' : ',';
    const bool first_row = row->num == -1;
    const size_t prev_row_size = row->len;

    row->len = 0;
    row->num += 1;
    row->line.len = 0;
    out->len = 0;
    out->num = row->num;
    out->internal = NULL;

    char buf[32];
    size_t buf_used = 0;
    size_t cell_offset = 0;
    size_t cell_len = 0;
    size_t trailing_spaces = 0;

    bool reading_row = true;
    int ch = -1;
    while (ch == -1) {
        int c = reader_nextch(reader);
        if (c < 0) return CSV_FALSE;
        if (c == '\n') {
            if (has_flag(reader, CSV_SKIP_EMPTY_ROWS)) continue;
            out->internal = row;
            reader->good_row_num += 1;
            return CSV_TRUE;
        }
        if ((char) c == '\xEF' && has_flag(reader, CSV_STRIP_BOM)) {
            c = reader_nextch(reader);
            if ((char) c == '\xBB') {
                c = reader_nextch(reader);
                if ((char) c == '\xBF') {
                    c = reader_nextch(reader);
                } else {
                    buf[buf_used++] = '\xEF';
                    buf[buf_used++] = '\xBB';
                    cell_len += 2;
                }
            } else {
                buf[buf_used++] = '\xEF';
                cell_len += 1;
            }
        }
        ch = c;
    }

    while (reading_row) {
        CellState state = CELL_START;
        bool reading_cell = true;

        if (buf_used >= sizeof buf) {
            if (linebuf_append(&row->line, buf, buf_used, &reader->alloc) != 0)
                return set_error_bool(reader, CSV_ERR_ALLOC);
            buf_used = 0;
        }

        while (reading_cell) {
            bool append_ch = false;
            if (reader->err_code != CSV_ERR_NONE) return CSV_FALSE;

            if (ch < 0) {
                if (reader->err_code != CSV_ERR_NONE) return CSV_FALSE;
                reading_row = false;
                break;
            }

            switch (state) {
                case CELL_START: {
                    if (ch == quote) {
                        state = CELL_QUOTED;
                    } else if (ch == sep) {
                        reading_cell = false;
                    } else if (ch == '\n') {
                        reading_cell = false;
                        reading_row = false;
                    } else if (ch != ' ' || !has_flag(reader, CSV_STRIP_WHITESPACE)) {
                        append_ch = true;
                        state = CELL_UNQUOTED;
                    }
                    break;
                }

                case CELL_QUOTED: {
                    if (ch == quote) state = CELL_QUOTE_SEEN;
                    else append_ch = true;
                    break;
                }

                case CELL_QUOTE_SEEN: {
                    if (ch == quote) {
                        state = CELL_QUOTED;
                        append_ch = true;
                    } else if (ch == sep) {
                        reading_cell = false;
                    } else if (ch == '\n') {
                        reading_cell = false;
                        reading_row = false;
                    } else if (ch != ' ' || !has_flag(reader, CSV_STRIP_WHITESPACE)) {
                        return set_error_bool(reader, CSV_ERR_UNEXPECTED_TEXT);
                    } else state = CELL_QUOTES_CLOSED;
                    break;
                }

                case CELL_UNQUOTED: {
                    if (ch == quote) {
                        if (has_flag(reader, CSV_ALLOW_QUOTES_IN_UNQUOTED_CELL)) {
                            append_ch = true;
                        } else return set_error_bool(reader, CSV_ERR_UNEXPECTED_QUOTES);
                    } else if (ch == sep) {
                        reading_cell = false;
                    } else if (ch == '\n') {
                        reading_cell = false;
                        reading_row = false;
                    } else if (ch == ' ' && has_flag(reader, CSV_STRIP_WHITESPACE)) {
                        trailing_spaces += 1;
                    } else append_ch = true;
                    break;
                }

                case CELL_QUOTES_CLOSED: {
                    if (ch == sep) {
                        reading_cell = false;
                    } else if (ch == '\n') {
                        reading_cell = false;
                        reading_row = false;
                    } else if (ch != ' ' || !has_flag(reader, CSV_STRIP_WHITESPACE)) {
                        return set_error_bool(reader, CSV_ERR_UNEXPECTED_TEXT);
                    }
                    break;
                }
            }

            if (append_ch) {
                size_t n = trailing_spaces + 1;
                trailing_spaces = 0;
                cell_len += n;
                while (n--) {
                    buf[buf_used++] = (n > 0) ? ' ' : (char) ch;
                    if (buf_used >= sizeof buf) {
                        if (linebuf_append(&row->line, buf, buf_used, &reader->alloc) != 0)
                            return set_error_bool(reader, CSV_ERR_ALLOC);
                        buf_used = 0;
                    }
                }
            }

            if (reading_row) ch = reader_nextch(reader);
        }

        if (buf_used >= sizeof buf) {
            if (linebuf_append(&row->line, buf, buf_used, &reader->alloc) != 0)
                return set_error_bool(reader, CSV_ERR_ALLOC);
            buf_used = 0;
        }
        buf[buf_used++] = '\0';

        if (cell_len == 0 && has_flag(reader, CSV_REJECT_EMPTY_CELLS))
            return set_error_bool(reader, CSV_ERR_EMPTY_CELL);

        if (irow_push(row, cell_offset, cell_len, &reader->alloc) != 0)
            return set_error_bool(reader, CSV_ERR_ALLOC);

        cell_offset += cell_len + 1;
        cell_len = 0;
        trailing_spaces = 0;
    }

    if (buf_used > 0 && linebuf_append(&row->line, buf, buf_used, &reader->alloc) != 0)
        return set_error_bool(reader, CSV_ERR_ALLOC);

    if (has_flag(reader, CSV_REJECT_UNEVEN_ROWS) && !first_row && row->len != prev_row_size) {
        return set_error_bool(reader, CSV_ERR_UNEVEN_ROW);
    }

    out->len = row->len;
    out->internal = row;
    reader->good_row_num += 1;
    return CSV_TRUE;
}

const char* CSV_GetCell(const CSV_Row* row, size_t idx) {
    if (!row->internal) return NULL;
    InternalRow* irow = row->internal;
    if (irow->num != row->num) return NULL;
    if (idx >= irow->len) return NULL;
    return irow->line.buf + irow->cells[idx].offset;
}

size_t CSV_GetCellLen(const CSV_Row* row, size_t idx) {
    InternalRow* irow = row->internal;
    if (irow->num != row->num) return 0;
    if (idx >= irow->len) return 0;
    return irow->cells[idx].len;
}

int64_t CSV_GetReaderRowNumber(const CSV_Reader* reader) {
    return reader->good_row_num;
}

uint64_t CSV_GetReaderLine(const CSV_Reader* reader) {
    return reader->line;
}

int64_t CSV_GetReaderOffset(const CSV_Reader* reader) {
    return reader->input.offset(reader->input.userdata);
}

void CSV_CloseReader(CSV_Reader* reader) {
    irow_free(&reader->irow, &reader->alloc);
    reader->input.offset(reader->input.userdata);
    csv_free(&reader->alloc, reader);
}

CSV_ErrorCode CSV_GetError(const CSV_Reader* reader) {
    return reader->err_code;
}

uint64_t CSV_GetErrorLine(const CSV_Reader* reader) {
    return reader->err_line;
}

int64_t CSV_GetErrorOffset(const CSV_Reader* reader) {
    return reader->err_offset;
}

const char* CSV_ErrorToStr(CSV_ErrorCode error) {
    switch (error) {
        case CSV_ERR_NONE: return "none";
        case CSV_ERR_ALLOC: return "allocation failure";
        case CSV_ERR_IO: return "IO error";
        case CSV_ERR_UNEXPECTED_TEXT: return "unexpected text";
        case CSV_ERR_ILLEGAL_CHAR: return "illegal character";
        case CSV_ERR_QUOTES_IN_UNQUOTED_CELL: return "quotes outside of quoted cell";
        case CSV_ERR_UNEVEN_ROW: return "uneven row";
        case CSV_ERR_UNCLOSED_QUOTES: return "unclosed quotes";
        case CSV_ERR_EMPTY_CELL: return "empty cell";
        case CSV_ERR_UNEXPECTED_QUOTES: return "unexpected quotes";
        default: return "unknown error";
    }
}

static CSV_Reader* reader_new(uint32_t flags, CSV_Allocator* alloc) {
    CSV_Allocator actual_alloc = alloc ? *alloc : libc_allocator;

    CSV_Reader* reader = csv_calloc(&actual_alloc, 1, sizeof(CSV_Reader));
    if (!reader) return NULL;

    if (irow_init(&reader->irow, &actual_alloc) != 0) {
        csv_free(&actual_alloc, reader);
        return NULL;
    }

    reader->alloc = actual_alloc;
    reader->saved_ch = -1;
    reader->err_offset = -1;
    reader->flags = flags;
    reader->line = 1;
    reader->good_row_num = -1;

    return reader;
}

static int reader_nextch(CSV_Reader* reader) {
    CSV_InStream in = reader->input;

    int c;
    if (reader->saved_ch != -1) {
        c = reader->saved_ch;
        reader->saved_ch = -1;
    } else {
        c = in.read_char(in.userdata);
        if (c < 0) {
            if (in.is_error(in.userdata)) return set_error(reader, CSV_ERR_IO);
            return -1;
        }
    }

    if (c == '\0') return set_error(reader, CSV_ERR_ILLEGAL_CHAR);
    if (c == '\r') {
        reader->line += 1;
        int n = in.read_char(in.userdata);
        if (n < 0) {
            if (in.is_error(in.userdata)) return set_error(reader, CSV_ERR_IO);
            return -1;
        }
        if (n == '\n') {
            return '\n';
        }
        reader->saved_ch = n;
        return '\n';
    }
    if (c == '\n') {
        reader->line += 1;
    } else if (c < 0x20 && !(reader->flags & CSV_ALLOW_CONTROL_CHARACTERS)) {
        return set_error(reader, CSV_ERR_ILLEGAL_CHAR);
    }

    return c;
}

static int has_flag(const CSV_Reader* reader, uint32_t flag) {
    return (reader->flags & flag) != 0;
}

static int set_error(CSV_Reader* reader, CSV_ErrorCode error) {
    reader->err_code = error;
    reader->err_line = reader->line;
    reader->err_offset = reader->input.offset(reader->input.userdata);
    return -1;
}

static CSV_Bool set_error_bool(CSV_Reader* reader, CSV_ErrorCode error) {
    reader->err_code = error;
    reader->err_line = reader->line;
    reader->err_offset = reader->input.offset(reader->input.userdata);
    return CSV_FALSE;
}

static int linebuf_init(LineBuf* line, CSV_Allocator* alloc) {
    line->buf = csv_malloc(alloc, 64);
    if (!line->buf) return -1;

    line->len = 0;
    line->cap = 64;
    return 0;
}

static int linebuf_append(LineBuf* line, const char* data, size_t data_size, CSV_Allocator* alloc) {
    if (line->len + data_size <= line->cap) {
        memcpy(line->buf + line->len, data, data_size);
        line->len += data_size;
        return 0;
    }

    size_t upd_cap = line->cap * 2;
    while (upd_cap < line->len + data_size) {
        upd_cap *= 2;
        if (upd_cap > SIZE_MAX / 2) return -1;
    }

    void* upd_buf = csv_realloc(alloc, line->buf, upd_cap);
    if (!upd_buf) return -1;

    line->buf = upd_buf;
    line->cap = upd_cap;
    memcpy(line->buf + line->len, data, data_size);
    line->len += data_size;

    return 0;
}

static void linebuf_free(LineBuf* line, CSV_Allocator* alloc) {
    line->cap = 0;
    line->len = 0;
    csv_free(alloc, line->buf);
}

static int irow_init(InternalRow* row, CSV_Allocator* alloc) {
    if (linebuf_init(&row->line, alloc) != 0) return -1;

    row->cells = csv_malloc(alloc, sizeof(CellInfo) * 16);
    if (!row->cells) {
        linebuf_free(&row->line, alloc);
        return -1;
    }

    row->cap = 16;
    row->len = 0;
    row->num = -1;
    return 0;
}

static int irow_push(InternalRow* row, size_t cell_offset, size_t cell_len, CSV_Allocator* alloc) {
    if (row->len >= row->cap) {
        size_t upd_cap = row->cap * 2;
        void* upd_buf = csv_realloc(alloc, row->cells, sizeof(CellInfo) * upd_cap);
        if (!upd_buf) return -1;
        row->cells = upd_buf;
        row->cap = upd_cap;
    }

    row->cells[row->len].len = cell_len;
    row->cells[row->len].offset = cell_offset;
    row->len += 1;

    return 0;
}

static void irow_free(InternalRow* row, CSV_Allocator* alloc) {
    csv_free(alloc, row->cells);
    linebuf_free(&row->line, alloc);
}

static CSV_Bool validate_allocator(const CSV_Allocator* alloc) {
    return alloc && alloc->a_malloc && alloc->a_free && alloc->a_realloc && alloc->a_calloc;
}

static CSV_Bool validate_stream(const CSV_InStream* stream) {
    return stream && stream->read_char && stream->is_error && stream->is_eof && stream->offset && stream->close;
}

static void* csv_malloc(CSV_Allocator* alloc, size_t size) {
    return alloc->a_malloc(alloc->userdata, size);
}

static void csv_free(CSV_Allocator* alloc, void* buf) {
    alloc->a_free(alloc->userdata, buf);
}

static void* csv_realloc(CSV_Allocator* alloc, void* buf, size_t size) {
    return alloc->a_realloc(alloc->userdata, buf, size);
}

static void* csv_calloc(CSV_Allocator* alloc, size_t count, size_t size) {
    return alloc->a_calloc(alloc->userdata, count, size);
}

static int fgetc_wrapper(void* file) {
    return fgetc(file);
}

static int ferror_wrapper(void* file) {
    return ferror(file);
}

static int feof_wrapper(void* file) {
    return feof(file);
}

static int64_t ftell_wrapper(void* file) {
#if defined(_WIN32)
    return _ftelli64(file);
#elif defined(__unix__) || defined(__APPLE__)
    return ftello(file);
#else
    return ftell(file);
#endif
}

static void fclose_wrapper(void* file) {
    fclose(file);
}

static void* malloc_wrapper(void* unused, size_t size) {
    (void) unused;
    return malloc(size);
}

static void free_wrapper(void* unused, void* buf) {
    (void) unused;
    return free(buf);
}

static void* realloc_wrapper(void* unused, void* buf, size_t size) {
    (void) unused;
    return realloc(buf, size);
}

static void* calloc_wrapper(void* unused, size_t count, size_t size) {
    (void) unused;
    return calloc(count, size);
}