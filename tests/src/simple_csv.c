#include <string.h>
#include <eccsv.h>

#include "utils/eassert.h"

int main(void) {
    static const char* col1[] = { "Name", "John", "Marco", "Agnesa", "Yuusuf", "Robin" };
    static const char* col2[] = { "Age", "33", "20", "19", "40", "49" };
    static const char* col3[] = { "Country", "United Kingdom", "Italy", "Albania", "Somalia", "United States" };
    static const char* col4[] = {
        "Comment",
        "this is a test comment",
        "testing, some, more, \",things\"",
        "",
        "foo",
        ""
    };

    CSV_Reader* csv = CSV_ReadFile("files/example1.csv", 0x0);
    eassert(csv);

    CSV_Row row;
    while (CSV_NextRow(csv, &row)) {
        size_t rownum = CSV_GetReaderRowNumber(csv);
        eassert(rownum < 6);
        eassert(row.num == rownum);
        eassert(row.len == 4);

        eassert(strcmp(CSV_GetCell(&row, 0), col1[row.num]) == 0);
        eassert(strcmp(CSV_GetCell(&row, 1), col2[row.num]) == 0);
        eassert(strcmp(CSV_GetCell(&row, 2), col3[row.num]) == 0);
        eassert(strcmp(CSV_GetCell(&row, 3), col4[row.num]) == 0);
        eassert(CSV_GetCellLen(&row, 0) == strlen(col1[row.num]));
    }
    eassert(CSV_GetError(csv) == CSV_ERR_NONE);

    CSV_CloseReader(csv);
    return 0;
}