#include <eccsv.h>
#include <string.h>
#include "utils/eassert.h"

int main(void) {
    static const char* col2[] = {"Idk", "No", "Pheraps"};

    CSV_Reader* csv = CSV_ReadFile("files/empty_rows.csv", CSV_SKIP_EMPTY_ROWS);
    eassert(csv);

    CSV_Row row;
    while (CSV_NextRow(csv, &row)) {
        const char* c = CSV_GetCell(&row, 0);
    }

    eassert(CSV_GetReaderRowNumber(csv) == 3);
    eassert(CSV_GetReaderLine(csv) == 6);

    CSV_CloseReader(csv);
    return 0;
}
