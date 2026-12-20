#pragma once

#include <cstddef>

namespace services::airport_search {

/** Longest search query kept (characters, without the NUL). */
constexpr size_t kMaxQueryLen = 16;

/**
 * Airport search match: true when every word of `query` appears somewhere
 * in the airport's ident or name ("sea" finds KSEA, "san fran" and "fran
 * san" both find KSFO). Query words are runs of letters and digits, so
 * spaces, "-" and "." all separate them. Case is ignored, and so is
 * punctuation in the name: "ohare", "o hare" find "Chicago O'Hare", and
 * "st johns", "st.johns" find "St. John's". A word never matches across a
 * space in the name ("sea" doesn't find "Boise Air"). Every query word is
 * compared in full, however long. A query with no letters or digits matches
 * every airport. Pure: no Arduino dependencies.
 */
bool matches(const char* ident, const char* name, const char* query);

}  // namespace services::airport_search
