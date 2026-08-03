/**
 * Unit tests for compute_score function
 *
 * These tests verify that the compute_score function returns correct
 * point values for known match sizes using the scoring table.
 *
 * Requirements tested: 20.1, 20.2, 20.3, 20.4, 20.5, 20.6, 20.7
 */

#include <catch2/catch_test_macros.hpp>
#include "game/scoring.hpp"

// -----------------------------------------------------------------------
// 8.1 Score3Match: match_size=3 returns table_3 value
// Validates: Requirement 20.1
// -----------------------------------------------------------------------
TEST_CASE("Scoring: Score3Match", "[scoring]") {
    int result = compute_score(3, 100, 200, 400, 800, 1600);
    CHECK(result == 100);
}

// -----------------------------------------------------------------------
// 8.2 Score5Match: match_size=5 returns table_5 value
// Validates: Requirement 20.2
// -----------------------------------------------------------------------
TEST_CASE("Scoring: Score5Match", "[scoring]") {
    int result = compute_score(5, 100, 200, 400, 800, 1600);
    CHECK(result == 400);
}

// -----------------------------------------------------------------------
// 8.3 Score7Match: match_size=7 returns table_7 value
// Validates: Requirement 20.3
// -----------------------------------------------------------------------
TEST_CASE("Scoring: Score7Match", "[scoring]") {
    int result = compute_score(7, 100, 200, 400, 800, 1600);
    CHECK(result == 1600);
}

// -----------------------------------------------------------------------
// 8.4 Score8Match: match_size=8 returns table_7 * 3^1 = 4800
// Validates: Requirement 20.4
// -----------------------------------------------------------------------
TEST_CASE("Scoring: Score8Match", "[scoring]") {
    int result = compute_score(8, 100, 200, 400, 800, 1600);
    CHECK(result == 4800);
}

// -----------------------------------------------------------------------
// 8.5 Score10Match: match_size=10 returns table_7 * 3^3 = 43200
// Validates: Requirement 20.5
// -----------------------------------------------------------------------
TEST_CASE("Scoring: Score10Match", "[scoring]") {
    int result = compute_score(10, 100, 200, 400, 800, 1600);
    CHECK(result == 43200);
}

// -----------------------------------------------------------------------
// 8.6 Score2Match: match_size=2 returns 0 (below minimum)
// Validates: Requirement 20.6
// -----------------------------------------------------------------------
TEST_CASE("Scoring: Score2Match", "[scoring]") {
    int result = compute_score(2, 100, 200, 400, 800, 1600);
    CHECK(result == 0);
}

// -----------------------------------------------------------------------
// 8.7 Score0Match: match_size=0 returns 0 (below minimum)
// Validates: Requirement 20.7
// -----------------------------------------------------------------------
TEST_CASE("Scoring: Score0Match", "[scoring]") {
    int result = compute_score(0, 100, 200, 400, 800, 1600);
    CHECK(result == 0);
}