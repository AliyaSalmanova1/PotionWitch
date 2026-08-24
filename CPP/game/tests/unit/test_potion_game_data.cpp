#include <catch2/catch_test_macros.hpp>

#include "engine/project_paths.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <map>
#include <string>

#include <nlohmann/json.hpp>

TEST_CASE("Potion Witch recipes identify exactly one card per day",
          "[potion_witch][game_data]") {
    std::ifstream input(project_paths::assets_dir() + "/GameData.json");
    REQUIRE(input.is_open());

    nlohmann::json game_data;
    input >> game_data;

    const auto& variations = game_data.at("potion_witch_card_variations");

    const auto& first_day_cards = variations.at(0).at("days").at(0).at("cards");
    std::map<std::string, std::size_t> first_day_slots;
    for (const auto& card : first_day_cards) {
        first_day_slots.emplace(card.at("potion").get<std::string>(),
                                card.at("fairy_index").get<std::size_t>());
    }
    CHECK(first_day_slots.at("Truth Potion") == 0);  // Moon Fairy
    CHECK(first_day_slots.at("Love Potion") == 1);   // Flower Fairy

    for (std::size_t variation_index = 0; variation_index < variations.size();
         ++variation_index) {
        const auto& days = variations.at(variation_index).at("days");
        for (std::size_t day_index = 0; day_index < days.size(); ++day_index) {
            std::map<std::array<std::string, 2>, std::string> recipe_owners;
            for (const auto& card : days.at(day_index).at("cards")) {
                for (const auto& option : card.at("options")) {
                    REQUIRE(option.size() == 2);
                    std::array<std::string, 2> ingredients {
                        option.at(0).get<std::string>(),
                        option.at(1).get<std::string>()
                    };
                    std::sort(ingredients.begin(), ingredients.end());

                    const auto [existing, inserted] = recipe_owners.emplace(
                        ingredients, card.at("potion").get<std::string>());
                    INFO("Variation " << variation_index + 1 << ", day " << day_index + 1
                         << ": " << ingredients[0] << " + " << ingredients[1]
                         << " is assigned to both " << existing->second << " and "
                         << card.at("potion").get<std::string>());
                    CHECK(inserted);
                }
            }
        }
    }
}
