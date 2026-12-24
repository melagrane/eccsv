#include <eccsv.h>
#include <string.h>
#include "utils/eassert.h"

int main(void) {
    static const char* col1[] = {"Name", "Mike", "\"Someone\""};
    static const char* col2[] = {"Age", "10", "20"};

    CSV_Reader* csv = CSV_ReadFile(
        "files/sq_semicolon.csv",
        CSV_USE_SEMICOLON_SEPARATOR | CSV_USE_SINGLE_QUOTES);
    eassert(csv);

    CSV_Row row;
    while (CSV_NextRow(csv, &row)) {
        eassert(strcmp(CSV_GetCell(&row, 0), col1[row.num]) == 0);
        eassert(strcmp(CSV_GetCell(&row, 1), col2[row.num]) == 0);
    }

    CSV_CloseReader(csv);
    return 0;
}