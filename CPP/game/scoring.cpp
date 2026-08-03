#include "game/scoring.hpp"
#include <climits>

int compute_score(int match_size, int table_3, int table_4, int table_5,
                  int table_6, int table_7) {
    if (match_size < 3) return 0;
    if (match_size == 3) return table_3;
    if (match_size == 4) return table_4;
    if (match_size == 5) return table_5;
    if (match_size == 6) return table_6;
    if (match_size == 7) return table_7;
    long long bonus = static_cast<long long>(table_7);
    for (int i = 7; i < match_size; ++i) {
        bonus *= 3;
        if (bonus > INT_MAX) {
            bonus = INT_MAX;
            break;
        }
    }
    return static_cast<int>(bonus);
}