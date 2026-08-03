#ifndef SCORING_HPP
#define SCORING_HPP

/**
 * Compute score for a match group.
 * Pure function — no side effects, no state.
 * Returns table value for sizes 3–7, table_7 * 3^(size-7) for sizes > 7, clamped to INT_MAX, and 0 for sizes < 3.
 */
int compute_score(int match_size, int table_3, int table_4, int table_5,
                  int table_6, int table_7);

#endif // SCORING_HPP