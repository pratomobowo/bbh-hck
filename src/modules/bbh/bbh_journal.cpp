#include "bbh_journal.h"

#include <ArduinoJson.h>
#include <map>

#include "core/sd_functions.h"

#define JOURNAL_JSONL "/journal.jsonl"
#define JOURNAL_REPORT "/journal-report.md"
#define JOURNAL_TAIL_KEEP 100 // ring buffer for report/tail reads

static String esc(const String &s) {
    String o;
    o.reserve(s.length() + 8);
    for (const char c : s) {
        if (c == '"' || c == '\\') o += '\\';
        o += c;
    }
    return o;
}

void bbhJournal::log(const char *kind, const String &detail) {
    FS *fs = nullptr;
    if (!getFsStorage(fs)) return;
    File f = fs->open(JOURNAL_JSONL, "a");
    if (!f) return;
    f.printf("{\"ts\":%lu,\"kind\":\"%s\",\"detail\":\"%s\"}\n",
             (unsigned long)millis(), kind, esc(detail).c_str());
    f.close();
}

// Read all lines; aggregate counts by kind; keep last N in a ring.
static size_t readJournal(std::map<String, int> &counts, std::vector<String> &ring, int keep) {
    counts.clear();
    ring.clear();
    FS *fs = nullptr;
    if (!getFsStorage(fs)) return 0;
    File f = fs->open(JOURNAL_JSONL);
    if (!f) return 0;
    size_t total = 0;
    while (f.available() > 0) {
        String line = f.readStringUntil('\n');
        if (line.length() == 0) continue;
        total++;
        // kind = between first \""kind\":\"" and next \""
        const int k = line.indexOf("\"kind\":\"");
        if (k >= 0) {
            const int s2 = k + 8;
            const int e = line.indexOf('\"', s2);
            if (e > s2) counts[line.substring(s2, e)]++;
        }
        ring.push_back(line);
        if ((int)ring.size() > keep) ring.erase(ring.begin());
    }
    f.close();
    return total;
}

void bbhJournal::showTail(int n) {
    if (n <= 0) n = 20;
    std::map<String, int> counts;
    std::vector<String> ring;
    const size_t total = readJournal(counts, ring, n);
    Serial.printf("JOURNAL tail (%u of %u)\n", (unsigned)ring.size(), (unsigned)total);
    for (const String &line : ring) Serial.println(line);
}

bool bbhJournal::report(const String &path) {
    const String out = path.length() ? path : String(JOURNAL_REPORT);
    std::map<String, int> counts;
    std::vector<String> ring;
    const size_t total = readJournal(counts, ring, JOURNAL_TAIL_KEEP);

    String md;
    md.reserve(4096);
    md += "# BBH HCK — Engagement Report\n\n";
    md += "- Generated at t=" + String((unsigned long)millis()) + " ms\n";
    md += "- Total events: " + String((unsigned)total) + "\n\n";
    md += "## Events by kind\n\n";
    for (const auto &kv : counts) {
        md += "- " + kv.first + ": " + String(kv.second) + "\n";
    }
    md += "\n## Timeline (last " + String((unsigned)ring.size()) + ")\n\n";
    for (const String &line : ring) {
        md += "- " + line + "\n";
    }

    FS *fs = nullptr;
    if (getFsStorage(fs)) {
        File f = fs->open(out, "w");
        if (f) {
            f.print(md);
            f.close();
            Serial.printf("JOURNAL report -> %s (%u events)\n", out.c_str(), (unsigned)total);
        }
    }
    Serial.println("JOURNAL start");
    Serial.print(md);
    Serial.println("JOURNAL end");
    log("report.generated", out + " events=" + String((unsigned)total));
    return total > 0;
}
