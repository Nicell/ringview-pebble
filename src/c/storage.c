#include "storage.h"

#include <pebble.h>
#include <string.h>

#define PERSIST_SUMMARY 1
#define SUMMARY_MAGIC 0x52564d33

typedef struct {
  uint32_t magic;
  SummaryData summary;
} PersistedSummary;

static bool summary_valid(const SummaryData *summary) {
  return protocol_summary_valid(summary);
}

bool storage_load_summary(SummaryData *summary) {
  PersistedSummary stored;
  if (!summary ||
      persist_read_data(PERSIST_SUMMARY, &stored, sizeof(stored)) !=
        (int)sizeof(stored) || stored.magic != SUMMARY_MAGIC ||
      !summary_valid(&stored.summary))
    return false;
  *summary = stored.summary;
  return true;
}

void storage_save_summary(const SummaryData *summary) {
  if (!summary_valid(summary)) return;
  PersistedSummary previous;
  if (persist_read_data(PERSIST_SUMMARY, &previous, sizeof(previous)) ==
        (int)sizeof(previous) && previous.magic == SUMMARY_MAGIC &&
      !memcmp(&previous.summary, summary, sizeof(*summary)))
    return;
  PersistedSummary stored = {
    .magic = SUMMARY_MAGIC,
    .summary = *summary
  };
  persist_write_data(PERSIST_SUMMARY, &stored, sizeof(stored));
}

void storage_delete_summary(void) {
  persist_delete(PERSIST_SUMMARY);
}
