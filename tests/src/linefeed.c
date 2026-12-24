#include <string.h>
#include <eccsv.h>
#include "utils/eassert.h"

int main(void) {
    static const char* col1[] = {"Id", "01", "02"};
    static const char* col2[] = {"Product", "Apple", "Banana"};
    static const char* col3[] = {"Price", "1", "3"};

    CSV_Reader* csv = CSV_ReadFile("files/linefeed.csv", 0x0);
    eassert(csv);

    CSV_Row row;
    while (CSV_NextRow(csv, &row)) {
        eassert(strcmp(CSV_GetCell(&row, 0), col1[row.num]) == 0);
        eassert(strcmp(CSV_GetCell(&row, 1), col2[row.num]) == 0);
        eassert(strcmp(CSV_GetCell(&row, 2), col3[row.num]) == 0);
    }

    CSV_CloseReader(csv);
    return 0;
}