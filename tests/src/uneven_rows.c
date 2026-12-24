#include <eccsv.h>
#include "utils/eassert.h"

int main(void) {
    CSV_Reader* csv = CSV_ReadFile("files/uneven_rows.csv", CSV_REJECT_UNEVEN_ROWS);
    eassert(csv);

    CSV_Row row;
    while (CSV_NextRow(csv, &row)) {
        (void) 0;
    }

    eassert(CSV_GetError(csv) == CSV_ERR_UNEVEN_ROW);
    eassert(CSV_GetReaderLine(csv) == 6);
    eassert(CSV_GetReaderRowNumber(csv) == 4);

    CSV_CloseReader(csv);
    return 0;
}
