#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// Shared search query for the VST plugin lists (Config page, Master FX panel,
// instrument picker). A list shows all of its entries while the query is empty,
// otherwise only entries whose name/vendor contains the query (case-insensitive).
#define VST_SEARCH_MAXLEN 32

// shared search text box dimensions (x/y are positioned by the owning list)
#define VST_SEARCH_W 140
#define VST_SEARCH_H 12

extern char vstSearchQuery[VST_SEARCH_MAXLEN + 1];

bool vstSearchHasQuery(void);
void vstSearchClear(void);

// always true when there is no query
bool vstSearchMatch(const char *name, const char *vendor);

// Called after a plug-in re-scan: every list's row->index cache holds indices
// into the old plug-in list and must be rebuilt on the next draw.
void vstPluginFiltersInvalidate(void);

// The visible search field registers a redraw callback here. The textbox code
// calls vstSearchNotifyChanged() after every edit, so the open list refilters
// live while typing.
void vstSearchSetChangedCallback(void (*cb)(void));
void vstSearchNotifyChanged(void);
