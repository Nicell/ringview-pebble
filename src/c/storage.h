#pragma once

#include <stdbool.h>

#include "protocol.h"

bool storage_load_summary(SummaryData *summary);
void storage_save_summary(const SummaryData *summary);
void storage_delete_summary(void);
