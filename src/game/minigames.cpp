#include "game/minigames.h"

#include "game/input.h"
#include "render/imgui_layer.h"

#include "compiled/warning_off.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "compiled/warning_on.h"

namespace dynamon
{
namespace
{
using input::Key;

constexpr Float CELL = 54.0f;

ImU32 Rgb(const FVec3 &c, const Float alpha = 1.0f)
{
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, alpha));
}

void CenteredText(ImDrawList *draw, ImFont *font, const Float size, const ImVec2 &center, const ImU32 color, const char *text)
{
    const ImVec2 extent = font->CalcTextSizeA(size, 4000.0f, 0.0f, text);
    draw->AddText(font, size, ImVec2(center.x - extent.x * 0.5f, center.y - extent.y * 0.5f), color, text);
}

Bool Button(ImDrawList *draw, const ImVec2 &min, const ImVec2 &max, const char *label, const Bool selected)
{
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const Bool hovered = mouse.x >= min.x && mouse.x <= max.x && mouse.y >= min.y && mouse.y <= max.y;
    const ImU32 fill = selected ? IM_COL32(40, 150, 200, 240) : (hovered ? IM_COL32(40, 90, 130, 230) : IM_COL32(20, 40, 60, 220));
    draw->AddRectFilled(min, max, fill, 8.0f);
    draw->AddRect(min, max, selected ? IM_COL32(150, 240, 255, 255) : IM_COL32(90, 160, 200, 160), 8.0f, 0, 2.0f);
    CenteredText(draw, render::GetFonts().body, 19.0f, ImVec2((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f), IM_COL32(240, 248, 255, 255), label);
    return hovered && input::WasMousePressed(0);
}
} // namespace

Excavation::Cell &Excavation::At(const Int32 x, const Int32 y)
{
    return cells[static_cast<size_t>(y * WIDTH + x)];
}

void Excavation::Begin(const Bool is_fossil, const Int32 fossil_species, const UInt32 seed)
{
    random.seed(seed);
    isFossil = is_fossil;
    fossilSpecies = fossil_species;
    quality = 100;
    minerals.clear();
    summary.clear();
    chips.clear();
    tool = Tool::Chisel;
    timeTotal = is_fossil ? 75.0f : 45.0f;
    timeLeft = timeTotal;
    integrity = 100.0f;
    drillTick = 0.0f;
    sonarTimer = 0.0f;
    sonarCooldown = 0.0f;
    shake = 0.0f;
    doneTimer = -1.0f;
    finished = false;
    fossilCells = 0;

    std::uniform_int_distribution<Int32> depth_roll(2, 3);
    for (Cell &cell : cells)
    {
        cell = Cell{};
        cell.depth = depth_roll(random);
    }
    if (is_fossil)
    {
        // grow a bone-shaped blob from the middle
        Int32 x = WIDTH / 2;
        Int32 y = HEIGHT / 2;
        const Int32 target = 15;
        Int32 guard = 0;
        while (fossilCells < target && guard++ < 500)
        {
            Cell &cell = At(x, y);
            if (!cell.fossil)
            {
                cell.fossil = true;
                cell.depth = 3;
                fossilCells += 1;
            }
            const Int32 direction = std::uniform_int_distribution<Int32>(0, 5)(random);
            // favour horizontal growth so the fossil looks like a skeleton
            if (direction <= 1)
            {
                x += 1;
            }
            else if (direction <= 3)
            {
                x -= 1;
            }
            else if (direction == 4)
            {
                y += 1;
            }
            else
            {
                y -= 1;
            }
            x = std::clamp(x, 2, WIDTH - 3);
            y = std::clamp(y, 2, HEIGHT - 3);
        }
        // a couple of loose gems around it
        for (Int32 i = 0; i < 2; ++i)
        {
            Cell &cell = At(std::uniform_int_distribution<Int32>(0, WIDTH - 1)(random), std::uniform_int_distribution<Int32>(0, HEIGHT - 1)(random));
            if (!cell.fossil)
            {
                cell.gem = std::uniform_int_distribution<Int32>(0, 2)(random);
            }
        }
    }
    else
    {
        const Int32 gem_count = std::uniform_int_distribution<Int32>(5, 7)(random);
        Int32 placed = 0;
        Int32 guard = 0;
        while (placed < gem_count && guard++ < 200)
        {
            Cell &cell = At(std::uniform_int_distribution<Int32>(1, WIDTH - 2)(random), std::uniform_int_distribution<Int32>(1, HEIGHT - 2)(random));
            if (cell.gem >= 0)
            {
                continue;
            }
            const Int32 roll = std::uniform_int_distribution<Int32>(0, 99)(random);
            if (roll < 55)
            {
                cell.gem = std::uniform_int_distribution<Int32>(0, 2)(random);  // quartz
            }
            else if (roll < 95)
            {
                cell.gem = std::uniform_int_distribution<Int32>(3, 5)(random);  // crystal
            }
            else
            {
                cell.gem = static_cast<Int32>(MineralId::PrismCore);
            }
            placed += 1;
        }
    }
}

void Excavation::Hit(const Int32 x, const Int32 y, const Bool drill, const FVec2 &screen)
{
    if (x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT)
    {
        return;
    }
    Cell &cell = At(x, y);
    if (cell.depth > 0)
    {
        cell.depth -= 1;
        const UInt32 colors[] = {IM_COL32(150, 110, 70, 255), IM_COL32(120, 90, 60, 255), IM_COL32(180, 150, 110, 255)};
        for (Int32 i = 0; i < (drill ? 2 : 4); ++i)
        {
            Chip chip;
            chip.position = screen;
            chip.velocity = FVec2{std::uniform_real_distribution<Float>(-160.0f, 160.0f)(random), std::uniform_real_distribution<Float>(-260.0f, -60.0f)(random)};
            chip.life = 0.6f;
            chip.color = colors[i % 3];
            chips.push_back(chip);
        }
        return;
    }
    // already exposed: the tool now strikes what lies there
    if (cell.fossil)
    {
        integrity = std::max(0.0f, integrity - (drill ? 3.0f : 1.0f));
        shake = 0.2f;
    }
    else if (cell.gem >= 0 && !cell.gemBroken && !cell.collected && drill)
    {
        if (std::uniform_int_distribution<Int32>(0, 99)(random) < 25)
        {
            cell.gemBroken = true;
            shake = 0.25f;
        }
    }
}

Bool Excavation::IsComplete()
{
    if (isFossil)
    {
        for (const Cell &cell : cells)
        {
            if (cell.fossil && cell.depth > 0)
            {
                return false;
            }
        }
        return true;
    }
    for (const Cell &cell : cells)
    {
        if (cell.gem >= 0 && !cell.gemBroken && cell.depth > 0)
        {
            return false;
        }
    }
    return true;
}

void Excavation::Finish(const Bool timed_out)
{
    finished = true;
    doneTimer = 2.6f;
    for (Cell &cell : cells)
    {
        if (cell.gem >= 0 && !cell.gemBroken && cell.depth == 0)
        {
            cell.collected = true;
            minerals.push_back(cell.gem);
        }
    }
    if (isFossil)
    {
        Int32 exposed = 0;
        for (const Cell &cell : cells)
        {
            exposed += cell.fossil && cell.depth == 0 ? 1 : 0;
        }
        Float result = integrity;
        if (timed_out)
        {
            const Float fraction = fossilCells > 0 ? static_cast<Float>(exposed) / fossilCells : 0.0f;
            result = integrity * (0.3f + 0.4f * fraction);
        }
        quality = std::clamp(static_cast<Int32>(result), 10, 100);
        char text[160];
        std::snprintf(text, sizeof(text), "%s fossil recovered  -  condition %d%%", GetSpecies(fossilSpecies).name, quality);
        summary = text;
        if (timed_out)
        {
            summary += "  (time ran out, it cracked)";
        }
    }
    else
    {
        summary = minerals.empty() ? "Nothing usable survived." : "Recovered " + std::to_string(minerals.size()) + " mineral(s)";
    }
}

MinigameResult Excavation::Update(const Float elapsed)
{
    ImGuiIO &io = ImGui::GetIO();
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const render::Fonts &fonts = render::GetFonts();
    const ImVec2 display = io.DisplaySize;

    if (!finished)
    {
        timeLeft -= elapsed;
        sonarTimer = std::max(0.0f, sonarTimer - elapsed);
        sonarCooldown = std::max(0.0f, sonarCooldown - elapsed);
        if (input::WasPressed(Key::Num1))
        {
            tool = Tool::Drill;
        }
        if (input::WasPressed(Key::Num2))
        {
            tool = Tool::Chisel;
        }
        if (input::WasPressed(Key::Num3))
        {
            tool = Tool::Sonar;
        }
        if (input::WasPressed(Key::Backspace) || input::WasPressed(Key::Escape))
        {
            return MinigameResult::Cancelled;
        }
    }
    shake = std::max(0.0f, shake - elapsed);

    // background dim
    draw->AddRectFilled(ImVec2(0, 0), display, IM_COL32(4, 8, 14, 215));
    const Float grid_w = WIDTH * CELL;
    const Float grid_h = HEIGHT * CELL;
    Float ox = (display.x - grid_w) * 0.5f;
    Float oy = (display.y - grid_h) * 0.5f + 20.0f;
    if (shake > 0.0f)
    {
        ox += std::sin(shake * 90.0f) * 4.0f;
        oy += std::cos(shake * 70.0f) * 3.0f;
    }

    CenteredText(draw, fonts.large, 30.0f, ImVec2(display.x * 0.5f, oy - 74.0f), IM_COL32(255, 235, 170, 255),
                 isFossil ? "EXCAVATION  -  Fossil signal" : "EXCAVATION  -  Mineral cluster");

    // hovered cell
    const ImVec2 mouse = io.MousePos;
    const Int32 hx = static_cast<Int32>(std::floor((mouse.x - ox) / CELL));
    const Int32 hy = static_cast<Int32>(std::floor((mouse.y - oy) / CELL));
    const Bool inside = hx >= 0 && hy >= 0 && hx < WIDTH && hy < HEIGHT;

    // tool use
    if (!finished && inside)
    {
        const FVec2 screen{mouse.x, mouse.y};
        if (tool == Tool::Drill && input::IsMouseDown(0))
        {
            drillTick -= elapsed;
            if (drillTick <= 0.0f)
            {
                drillTick = 0.11f;
                Hit(hx, hy, true, screen);
                for (Int32 dy = -1; dy <= 1; ++dy)
                {
                    for (Int32 dx = -1; dx <= 1; ++dx)
                    {
                        if ((dx != 0 || dy != 0) && std::uniform_int_distribution<Int32>(0, 99)(random) < 45)
                        {
                            Hit(hx + dx, hy + dy, true, screen);
                        }
                    }
                }
                shake = std::max(shake, 0.06f);
            }
        }
        else if (tool == Tool::Chisel && input::WasMousePressed(0))
        {
            Hit(hx, hy, false, screen);
        }
        else if (tool == Tool::Sonar && input::WasMousePressed(0) && sonarCooldown <= 0.0f)
        {
            sonarTimer = 2.5f;
            sonarCooldown = 7.0f;
        }
    }

    // grid
    draw->AddRectFilled(ImVec2(ox - 8, oy - 8), ImVec2(ox + grid_w + 8, oy + grid_h + 8), IM_COL32(40, 28, 20, 255), 10.0f);
    for (Int32 y = 0; y < HEIGHT; ++y)
    {
        for (Int32 x = 0; x < WIDTH; ++x)
        {
            const Cell &cell = At(x, y);
            const ImVec2 a(ox + x * CELL + 1, oy + y * CELL + 1);
            const ImVec2 b(a.x + CELL - 2, a.y + CELL - 2);
            const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
            // exposed floor
            draw->AddRectFilled(a, b, IM_COL32(58, 42, 30, 255), 4.0f);
            if (cell.depth == 0)
            {
                if (cell.fossil)
                {
                    const Float condition = integrity / 100.0f;
                    const FVec3 bone{0.93f, 0.88f * (0.7f + 0.3f * condition), 0.72f * (0.6f + 0.4f * condition)};
                    draw->AddRectFilled(ImVec2(a.x + 4, a.y + 4), ImVec2(b.x - 4, b.y - 4), Rgb(bone), 10.0f);
                    draw->AddCircleFilled(ImVec2(c.x - 9, c.y - 6), 5.0f, Rgb(bone * 0.8f));
                    draw->AddCircleFilled(ImVec2(c.x + 9, c.y + 7), 4.0f, Rgb(bone * 0.8f));
                    if (integrity < 60.0f)
                    {
                        draw->AddLine(ImVec2(a.x + 10, a.y + 8), ImVec2(b.x - 12, b.y - 10), IM_COL32(90, 70, 50, 255), 2.0f);
                    }
                }
                if (cell.gem >= 0 && !cell.collected)
                {
                    const FVec3 color = GetMineral(cell.gem).color;
                    if (cell.gemBroken)
                    {
                        draw->AddTriangleFilled(ImVec2(c.x - 12, c.y + 10), ImVec2(c.x - 2, c.y - 4), ImVec2(c.x + 4, c.y + 10), Rgb(color * 0.4f));
                        draw->AddTriangleFilled(ImVec2(c.x + 2, c.y + 12), ImVec2(c.x + 10, c.y - 2), ImVec2(c.x + 14, c.y + 12), Rgb(color * 0.4f));
                    }
                    else
                    {
                        const ImVec2 top(c.x, c.y - 18), right(c.x + 14, c.y), bottom(c.x, c.y + 18), left(c.x - 14, c.y);
                        draw->AddQuadFilled(top, right, bottom, left, Rgb(color));
                        draw->AddTriangleFilled(top, right, c, Rgb(FVec3{1.0f, 1.0f, 1.0f}, 0.45f));
                    }
                }
            }
            else
            {
                const FVec3 rock = cell.depth == 3 ? FVec3{0.36f, 0.27f, 0.20f} : (cell.depth == 2 ? FVec3{0.50f, 0.38f, 0.27f} : FVec3{0.66f, 0.54f, 0.40f});
                draw->AddRectFilled(a, b, Rgb(rock), 4.0f);
                // pebble texture
                const UInt32 h = static_cast<UInt32>(x * 73856093u ^ y * 19349663u);
                draw->AddCircleFilled(ImVec2(a.x + 8 + (h % 30), a.y + 10 + ((h >> 5) % 28)), 3.0f + (h % 3), Rgb(rock * 0.8f));
                draw->AddCircleFilled(ImVec2(a.x + 12 + ((h >> 9) % 26), a.y + 8 + ((h >> 13) % 30)), 2.0f, Rgb(rock * 1.15f));
                if (sonarTimer > 0.0f && (cell.fossil || cell.gem >= 0))
                {
                    const Float alpha = std::min(1.0f, sonarTimer) * 0.8f;
                    const FVec3 color = cell.fossil ? FVec3{1.0f, 0.85f, 0.3f} : GetMineral(cell.gem).color;
                    draw->AddRect(ImVec2(a.x + 5, a.y + 5), ImVec2(b.x - 5, b.y - 5), Rgb(color, alpha), 6.0f, 0, 3.0f);
                }
            }
        }
    }
    // sonar sweep
    if (sonarTimer > 0.0f)
    {
        const Float t = 1.0f - sonarTimer / 2.5f;
        draw->AddCircle(ImVec2(ox + grid_w * 0.5f, oy + grid_h * 0.5f), t * grid_w * 0.8f, IM_COL32(80, 240, 255, static_cast<int>(200 * (1.0f - t))), 64, 3.0f);
    }
    // tool cursor
    if (inside && !finished)
    {
        const Int32 reach = tool == Tool::Drill ? 1 : 0;
        const ImVec2 a(ox + (hx - reach) * CELL, oy + (hy - reach) * CELL);
        const ImVec2 b(ox + (hx + reach + 1) * CELL, oy + (hy + reach + 1) * CELL);
        draw->AddRect(a, b, tool == Tool::Drill ? IM_COL32(255, 160, 60, 255) : IM_COL32(120, 230, 255, 255), 6.0f, 0, 3.0f);
    }
    // chips
    for (Chip &chip : chips)
    {
        chip.life -= elapsed;
        chip.velocity.y += 700.0f * elapsed;
        chip.position.x += chip.velocity.x * elapsed;
        chip.position.y += chip.velocity.y * elapsed;
        draw->AddRectFilled(ImVec2(chip.position.x - 3, chip.position.y - 3), ImVec2(chip.position.x + 3, chip.position.y + 3), chip.color);
    }
    chips.erase(std::remove_if(chips.begin(), chips.end(), [](const Chip &c) { return c.life <= 0.0f; }), chips.end());

    // side panel: tools
    const Float px = ox - 230.0f;
    const char *tool_labels[] = {"[1] Drill", "[2] Chisel", "[3] Sonar"};
    for (Int32 i = 0; i < 3; ++i)
    {
        const ImVec2 a(px, oy + i * 64.0f);
        if (Button(draw, a, ImVec2(a.x + 190.0f, a.y + 52.0f), tool_labels[i], static_cast<Int32>(tool) == i) && !finished)
        {
            tool = static_cast<Tool>(i);
        }
    }
    const char *tool_help[] = {"Hold: clears a 3x3 area fast.\nCan crack what it hits.", "Click: removes one layer.\nSafe and precise.", "Click: shows buried shapes\nfor a moment."};
    draw->AddText(fonts.small, 15.0f, ImVec2(px, oy + 200.0f), IM_COL32(200, 215, 235, 255), tool_help[static_cast<Int32>(tool)]);
    if (sonarCooldown > 0.0f)
    {
        char text[48];
        std::snprintf(text, sizeof(text), "Sonar recharging %.0fs", std::ceil(sonarCooldown));
        draw->AddText(fonts.small, 15.0f, ImVec2(px, oy + 250.0f), IM_COL32(120, 200, 230, 255), text);
    }

    // right panel: timer and integrity
    const Float rx = ox + grid_w + 30.0f;
    char text[96];
    std::snprintf(text, sizeof(text), "Time  %02d", std::max(0, static_cast<int>(std::ceil(timeLeft))));
    draw->AddText(fonts.large, 26.0f, ImVec2(rx, oy), timeLeft < 10.0f ? IM_COL32(255, 110, 90, 255) : IM_COL32(240, 248, 255, 255), text);
    draw->AddRectFilled(ImVec2(rx, oy + 40), ImVec2(rx + 180, oy + 52), IM_COL32(20, 30, 40, 255), 4.0f);
    draw->AddRectFilled(ImVec2(rx, oy + 40), ImVec2(rx + 180 * std::max(0.0f, timeLeft / timeTotal), oy + 52), IM_COL32(90, 200, 255, 255), 4.0f);
    if (isFossil)
    {
        std::snprintf(text, sizeof(text), "Condition  %d%%", static_cast<int>(integrity));
        draw->AddText(fonts.large, 26.0f, ImVec2(rx, oy + 80), integrity < 50.0f ? IM_COL32(255, 140, 90, 255) : IM_COL32(255, 235, 170, 255), text);
        draw->AddRectFilled(ImVec2(rx, oy + 120), ImVec2(rx + 180, oy + 132), IM_COL32(20, 30, 40, 255), 4.0f);
        draw->AddRectFilled(ImVec2(rx, oy + 120), ImVec2(rx + 180 * integrity / 100.0f, oy + 132), IM_COL32(255, 210, 110, 255), 4.0f);
    }
    draw->AddText(fonts.small, 15.0f, ImVec2(rx, oy + 160), IM_COL32(200, 215, 235, 255),
                  isFossil ? "Uncover every bone tile.\nDon't strike exposed bone." : "Uncover the crystals.\nThe drill may shatter them.");
    draw->AddText(fonts.small, 15.0f, ImVec2(rx, oy + grid_h - 20), IM_COL32(160, 175, 195, 255), "Backspace: leave");

    if (!finished)
    {
        if (IsComplete())
        {
            Finish(false);
        }
        else if (timeLeft <= 0.0f)
        {
            Finish(true);
        }
    }
    if (finished)
    {
        doneTimer -= elapsed;
        draw->AddRectFilled(ImVec2(0, display.y * 0.5f - 60), ImVec2(display.x, display.y * 0.5f + 60), IM_COL32(0, 0, 0, 200));
        CenteredText(draw, fonts.large, 30.0f, ImVec2(display.x * 0.5f, display.y * 0.5f - 18), IM_COL32(255, 235, 170, 255), summary.c_str());
        CenteredText(draw, fonts.body, 19.0f, ImVec2(display.x * 0.5f, display.y * 0.5f + 26), IM_COL32(200, 215, 235, 255), "Press Enter to continue");
        if (doneTimer < 2.2f && (input::WasPressed(Key::Enter) || input::WasPressed(Key::Space) || input::WasMousePressed(0)))
        {
            return MinigameResult::Finished;
        }
    }
    return MinigameResult::Ongoing;
}

void Awakening::Begin(const Int32 fossil_species, const Int32 fossil_quality)
{
    species = fossil_species;
    quality = fossil_quality;
    needle = 0.0f;
    velocity = 0.0f;
    bandCenter = 0.5f;
    bandWidth = 0.18f;
    resonance = 0.0f;
    timeInBand = 0.0f;
    timeTotal = 0.0f;
    timeLeft = 25.0f;
    time = 0.0f;
    doneTimer = -1.0f;
}

Float Awakening::GetScore() const
{
    return timeTotal > 0.0f ? std::clamp(timeInBand / timeTotal * 1.25f, 0.0f, 1.0f) : 0.0f;
}

MinigameResult Awakening::Update(const Float elapsed)
{
    ImGuiIO &io = ImGui::GetIO();
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const render::Fonts &fonts = render::GetFonts();
    const ImVec2 display = io.DisplaySize;
    const SpeciesInfo &info = GetSpecies(species);
    const FVec3 element = GetElementColor(info.element);
    time += elapsed;

    const Bool done = doneTimer >= 0.0f;
    Bool in_band = false;
    if (!done)
    {
        timeLeft -= elapsed;
        timeTotal += elapsed;
        // the band wanders more as the resonance grows
        bandCenter = 0.5f + std::sin(time * 0.9f) * 0.22f * (0.5f + resonance) + std::sin(time * 2.3f) * 0.06f;
        const Bool holding = input::IsDown(Key::Space) || input::IsMouseDown(0);
        velocity += (holding ? 1.9f : -1.6f) * elapsed;
        velocity = std::clamp(velocity, -0.9f, 0.9f);
        needle += velocity * elapsed;
        if (needle < 0.0f)
        {
            needle = 0.0f;
            velocity = 0.0f;
        }
        if (needle > 1.0f)
        {
            needle = 1.0f;
            velocity = 0.0f;
        }
        in_band = std::fabs(needle - bandCenter) < bandWidth * 0.5f;
        if (in_band)
        {
            timeInBand += elapsed;
            resonance = std::min(1.0f, resonance + elapsed / 6.0f);
        }
        else
        {
            resonance = std::max(0.0f, resonance - elapsed / 30.0f);
        }
        if (resonance >= 1.0f || timeLeft <= 0.0f)
        {
            doneTimer = 0.0f;
        }
        if (input::WasPressed(Key::Backspace) || input::WasPressed(Key::Escape))
        {
            return MinigameResult::Cancelled;
        }
    }
    else
    {
        doneTimer += elapsed;
    }

    draw->AddRectFilled(ImVec2(0, 0), display, IM_COL32(3, 6, 12, 225));
    const ImVec2 center(display.x * 0.42f, display.y * 0.52f);
    CenteredText(draw, fonts.large, 30.0f, ImVec2(display.x * 0.5f, display.y * 0.1f), IM_COL32(170, 240, 255, 255), "AWAKENING  -  Resonance chamber");

    // fossil with resonance rings
    const Float glow = done ? std::min(1.0f, doneTimer) : resonance;
    for (Int32 i = 0; i < 4; ++i)
    {
        const Float t = std::fmod(time * 0.6f + i * 0.25f, 1.0f);
        const Float alpha = (1.0f - t) * (0.15f + 0.6f * (in_band ? 1.0f : glow));
        draw->AddCircle(center, 70.0f + t * 220.0f, Rgb(element, alpha), 64, 3.0f);
    }
    draw->AddCircleFilled(center, 90.0f, Rgb(FVec3{0.85f, 0.8f, 0.68f} * (0.6f + 0.4f * glow)), 48);
    draw->AddCircle(center, 90.0f, Rgb(element, 0.4f + glow * 0.6f), 48, 5.0f);
    draw->AddCircleFilled(ImVec2(center.x - 22, center.y - 14), 18.0f, Rgb(FVec3{0.6f, 0.55f, 0.45f}));
    draw->AddCircleFilled(ImVec2(center.x + 26, center.y + 20), 14.0f, Rgb(FVec3{0.6f, 0.55f, 0.45f}));
    draw->AddCircleFilled(center, 30.0f + glow * 30.0f, Rgb(element, 0.25f + glow * 0.7f), 32);

    // meter
    const Float mx = display.x * 0.7f;
    const Float my = display.y * 0.22f;
    const Float mh = display.y * 0.56f;
    draw->AddRectFilled(ImVec2(mx, my), ImVec2(mx + 56, my + mh), IM_COL32(15, 25, 38, 255), 10.0f);
    const Float band_top = my + mh * (1.0f - (bandCenter + bandWidth * 0.5f));
    const Float band_bottom = my + mh * (1.0f - (bandCenter - bandWidth * 0.5f));
    draw->AddRectFilled(ImVec2(mx + 3, band_top), ImVec2(mx + 53, band_bottom), Rgb(element, in_band ? 0.85f : 0.45f), 6.0f);
    const Float ny = my + mh * (1.0f - needle);
    draw->AddRectFilled(ImVec2(mx - 14, ny - 3), ImVec2(mx + 70, ny + 3), IM_COL32(255, 255, 255, 255), 3.0f);
    draw->AddTriangleFilled(ImVec2(mx - 26, ny - 10), ImVec2(mx - 26, ny + 10), ImVec2(mx - 12, ny), IM_COL32(255, 255, 255, 255));
    draw->AddRect(ImVec2(mx, my), ImVec2(mx + 56, my + mh), IM_COL32(120, 200, 240, 180), 10.0f, 0, 2.0f);

    // resonance progress
    const Float bx = mx + 100.0f;
    draw->AddText(fonts.body, 19.0f, ImVec2(bx, my), IM_COL32(220, 235, 250, 255), "Resonance");
    draw->AddRectFilled(ImVec2(bx, my + 30), ImVec2(bx + 200, my + 48), IM_COL32(20, 30, 40, 255), 5.0f);
    draw->AddRectFilled(ImVec2(bx, my + 30), ImVec2(bx + 200 * resonance, my + 48), Rgb(element), 5.0f);
    char text[96];
    std::snprintf(text, sizeof(text), "Time  %d", std::max(0, static_cast<int>(std::ceil(timeLeft))));
    draw->AddText(fonts.body, 19.0f, ImVec2(bx, my + 66), IM_COL32(220, 235, 250, 255), text);
    draw->AddText(fonts.small, 15.0f, ImVec2(bx, my + 104), IM_COL32(190, 205, 225, 255),
                  "Hold SPACE (or mouse) to raise\nthe needle, release to let it fall.\nKeep it inside the glowing band.");

    if (done)
    {
        const Float alpha = std::min(1.0f, doneTimer * 1.5f);
        draw->AddRectFilled(ImVec2(0, 0), display, Rgb(FVec3{1.0f, 1.0f, 1.0f}, std::max(0.0f, 0.8f - doneTimer)));
        std::snprintf(text, sizeof(text), "%s has awakened!", info.name);
        CenteredText(draw, fonts.title, 54.0f, ImVec2(display.x * 0.5f, display.y * 0.82f), Rgb(element, alpha), text);
        std::snprintf(text, sizeof(text), "Resonance %d%%   Fossil condition %d%%   -   press Enter", static_cast<int>(GetScore() * 100.0f), quality);
        CenteredText(draw, fonts.body, 19.0f, ImVec2(display.x * 0.5f, display.y * 0.9f), Rgb(FVec3{0.85f, 0.9f, 1.0f}, alpha), text);
        if (doneTimer > 0.8f && (input::WasPressed(Key::Enter) || input::WasMousePressed(0)))
        {
            return MinigameResult::Finished;
        }
    }
    return MinigameResult::Ongoing;
}
} // namespace dynamon
