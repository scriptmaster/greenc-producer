/*
 ** producer_files.h - 2 functions.
 ** producer_open_file - Open a project using the native file dialog.
 ** producer_save_file - Save the arrangement using the native file dialog.
 ** See also: producer_files.c, project_write.h, producer_input.c.
 */
#pragma once

#include "producer.h"

void producer_project_title(producer_app* app, const char* path);
void producer_open_file(producer_app* app);
void producer_save_file(producer_app* app);
