#include <string.h>
#include <eccsv.h>
#include "utils/eassert.h"

int main(void) {
    static const char* col1[] = {"Yes", "No"};
    static const char* col2[] = {"No", "Yes"};

    CSV_Reader* csv = CSV_ReadFile("files/whitespace.csv", CSV_STRIP_WHITESPACE);
    eassert(csv);

    CSV_Row row;
    while (CSV_NextRow(csv, &row)) {
        eassert(strcmp(CSV_GetCell(&row, 0), col1[row.num]) == 0);
        eassert(strcmp(CSV_GetCell(&row, 1), col2[row.num]) == 0);
    }

    CSV_CloseReader(csv);
    return 0;
}