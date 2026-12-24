#include <eccsv.h>
#include <string.h>
#include "utils/eassert.h"

int main(void) {
    static const char* col1[] = {"Id", "01", "02", "03", "04"};
    static const char* col2[] = {"Payed", "YES", "NO", "NO", "NO"};

    CSV_Reader* csv = CSV_ReadFile("files/carriage_return.csv", 0x0);
    eassert(csv);

    CSV_Row row;
    while (CSV_NextRow(csv, &row)) {
        eassert(strcmp(CSV_GetCell(&row, 0), col1[row.num]) == 0);
        eassert(strcmp(CSV_GetCell(&row, 1), col2[row.num]) == 0);
    }
    eassert(CSV_GetError(csv) == CSV_ERR_NONE);

    CSV_CloseReader(csv);
    return 0;
}