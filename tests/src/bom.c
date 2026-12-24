#include <eccsv.h>
#include <string.h>
#include "utils/eassert.h"

int main(void) {
    CSV_Reader* csv = CSV_ReadFile("files/bom.csv", CSV_STRIP_BOM);
    eassert(csv);

    CSV_Row row;
    eassert(CSV_NextRow(csv, &row));
    eassert(strcmp(CSV_GetCell(&row, 0), "Time") == 0);

    CSV_CloseReader(csv);
    return 0;
}
