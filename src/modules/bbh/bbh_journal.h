#ifndef __BBH_JOURNAL_H__
#define __BBH_JOURNAL_H__

#include <WString.h>

// F8 Engagement Journal (BBH-FEATURES) — append-only activity timeline.
// Every rig action (profile/jam/capture/wids/sentry/karma) logs one JSON line
// to /journal.jsonl; `report` renders a markdown engagement summary.
namespace bbhJournal {
    void log(const char *kind, const String &detail); // one JSONL line
    bool report(const String &path);                  // markdown -> file + serial ("" = /journal-report.md)
    void showTail(int n);                             // last n events to serial
}

#endif
