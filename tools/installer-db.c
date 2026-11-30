/*
 * Build the Producer MSI database using the Windows Installer API.
 * The PowerShell driver supplies the tables, embedded cabinet and package ID.
 */
#include <windows.h>
#include <msi.h>
#include <msiquery.h>
#include <propidl.h>
#include <stdio.h>
#include <wchar.h>

static UINT execute_sql(MSIHANDLE database, const wchar_t* sql, MSIHANDLE records) {
    MSIHANDLE view = 0;
    UINT result = MsiDatabaseOpenViewW(database, sql, &view);
    if (result == ERROR_SUCCESS) {
        result = MsiViewExecute(view, records);
        MsiViewClose(view);
        MsiCloseHandle(view);
    }

    if (result != ERROR_SUCCESS) {
        fwprintf(stderr, L"Windows Installer SQL error %u: %ls\n", result, sql);
    }

    return result;
}

static UINT add_tables(MSIHANDLE database, const wchar_t* path) {
    FILE* input = _wfopen(path, L"rt, ccs=UTF-16LE");
    if (!input) {
        return ERROR_FILE_NOT_FOUND;
    }

    wchar_t line[4096];
    UINT result = ERROR_SUCCESS;
    while (result == ERROR_SUCCESS && fgetws(line, 4096, input)) {
        line[wcscspn(line, L"\r\n")] = L'\0';
        if (*line) {
            result = execute_sql(database, line, 0);
        }
    }
    if (ferror(input) && result == ERROR_SUCCESS) {
        result = ERROR_READ_FAULT;
    }
    fclose(input);
    return result;
}

static UINT add_cabinet(MSIHANDLE database, const wchar_t* path) {
    MSIHANDLE record = MsiCreateRecord(2);
    if (!record) {
        return ERROR_OUTOFMEMORY;
    }

    UINT result = MsiRecordSetStringW(record, 1, L"producer.cab");
    if (result == ERROR_SUCCESS) {
        result = MsiRecordSetStreamW(record, 2, path);
    }
    if (result == ERROR_SUCCESS) {
        result = execute_sql(database, L"INSERT INTO `_Streams` (`Name`, `Data`) VALUES (?, ?)", record);
    }
    MsiCloseHandle(record);
    return result;
}

static UINT add_summary(MSIHANDLE database, const wchar_t* id) {
    MSIHANDLE summary = 0;
    UINT result = MsiGetSummaryInformationW(database, NULL, 12, &summary);
    if (result != ERROR_SUCCESS) {
        return result;
    }

    const struct { UINT id, type; INT number; const wchar_t* text; } values[] = {
        {1, VT_I2, 1252, NULL},
        {2, VT_LPSTR, 0, L"Installation Database"},
        {3, VT_LPSTR, 0, L"GreenC Producer"},
        {4, VT_LPSTR, 0, L"GreenC"},
        {5, VT_LPSTR, 0, L"Installer, MSI, x64"},
        {6, VT_LPSTR, 0, L"Installs GreenC Producer for the current Windows user"},
        {7, VT_LPSTR, 0, L"x64;1033"},
        {9, VT_LPSTR, 0, id},
        {14, VT_I4, 500, NULL},
        {15, VT_I4, 10, NULL},
        {19, VT_I4, 2, NULL}
    };
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]) && result == ERROR_SUCCESS; ++i) {
        result = MsiSummaryInfoSetPropertyW(summary, values[i].id, values[i].type, values[i].number, NULL, values[i].text);
    }
    if (result == ERROR_SUCCESS) {
        result = MsiSummaryInfoPersist(summary);
    }
    MsiCloseHandle(summary);
    return result;
}

int wmain(int count, wchar_t** arguments) {
    if (count != 5) {
        fputws(L"Usage: installer-db package.msi tables.sql producer.cab {PACKAGE-GUID}\n", stderr);
        return 2;
    }

    MSIHANDLE database = 0;
    UINT result = MsiOpenDatabaseW(arguments[1], MSIDBOPEN_CREATE, &database);
    if (result == ERROR_SUCCESS) { result = add_tables(database, arguments[2]); }
    if (result == ERROR_SUCCESS) { result = add_cabinet(database, arguments[3]); }
    if (result == ERROR_SUCCESS) { result = add_summary(database, arguments[4]); }
    if (result == ERROR_SUCCESS) { result = MsiDatabaseCommit(database); }
    if (database) { MsiCloseHandle(database); }
    if (result != ERROR_SUCCESS) {
        fwprintf(stderr, L"Could not build the MSI database (Windows error %u).\n", result);
        return 1;
    }
    return 0;
}
