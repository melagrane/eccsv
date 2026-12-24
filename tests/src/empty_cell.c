#include <string.h>
#include <eccsv.h>
#include "utils/eassert.h"

int main(void) {

    CSV_Reader* csv = CSV_ReadFile("files/empty_cell.csv", CSV_REJECT_EMPTY_CELLS);
    eassert(csv);

    CSV_Row row;
    while (CSV_NextRow(csv, &row)) {}

    eassert(CSV_GetError(csv) == CSV_ERR_EMPTY_CELL);
    eassert(CSV_GetErrorLine(csv) == 2);

    CSV_CloseReader(csv);
    return 0;
}