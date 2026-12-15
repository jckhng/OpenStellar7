#pragma once

#include "stellar7/highscore_render.hpp"
#include "stellar7/menu_model.hpp"
#include <string_view>

namespace stellar7 {

enum class DialogButton { upper, single, lower };
std::vector<IndexedPageEffect> dialogButtonEffects(const std::vector<IndexedBitmap>& art,
    const BitmapFont& font,std::string_view label,ProjectedPoint origin,DialogButton style,
    MenuWidgetState state,std::uint16_t page);

void paintPlayableMenuPointer(IndexedPages& pages,const IndexedBitmap& pointer,
    ProjectedPoint origin,std::uint16_t back,std::uint16_t front);
enum class MainMenuPaint { rebuild, retained };
void paintPlayableMainMenu(IndexedPages& pages,const std::vector<IndexedBitmap>& art,
    const BitmapFont& font,const MenuModel& menu,std::optional<std::size_t> pressed,
    std::uint16_t back,std::uint16_t front,std::optional<ProjectedPoint> pointer=std::nullopt,
    MainMenuPaint paint=MainMenuPaint::rebuild);
void paintPlayableScores(IndexedPages& pages,const std::vector<IndexedBitmap>& art,
    const BitmapFont& font,const HighscoreTable& table,MenuWidgetState state,
    std::uint16_t back,std::uint16_t front,std::optional<ProjectedPoint> pointer=std::nullopt);

}
