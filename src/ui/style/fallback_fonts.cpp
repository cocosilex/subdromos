/**
 * @file
 * @brief Selection and merging of fallback fonts.
 */

#include "ui/style/fallback_fonts.hpp"

#include <fontconfig/fontconfig.h>

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>

// Private copy of the parser used by ImGui. Files are validated with it beforehand, because ImGui
// asserts on those it cannot read.
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "imstb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace subdromos::ui {
namespace {
// ImGui stores the source index of a glyph in 4 bits.
constexpr int max_sources = 15; ///< ImGui stores the source index of a glyph in 4 bits.

/**
 * @brief One sample character per script. A font is added for each character that is not covered yet.
 * The most common scripts come first, as the number of fonts is limited.
 */
constexpr char32_t samples[] = {
    U'\u0416', // Cyrillic
    U'\u03A9', // Greek
    U'\u1EC7', // Vietnamese
    U'\u6F22', // Han, traditional and Japanese
    U'\u6C49', // Han, simplified
    U'\u304B', // Hiragana
    U'\u30AB', // Katakana
    U'\uD55C', // Hangul
    U'\u0639', // Arabic
    U'\u05D0', // Hebrew
    U'\u0E01', // Thai
    U'\u0915', // Devanagari
    U'\u266A', // Symbols
    U'\u0995', // Bengali
    U'\u0B95', // Tamil
    U'\u0C15', // Telugu
    U'\u10D0', // Georgian
    U'\u0531', // Armenian
    U'\u0A95', // Gujarati
    U'\u0A15', // Gurmukhi
    U'\u0C95', // Kannada
    U'\u0D15', // Malayalam
    U'\u0D9A', // Sinhala
    U'\u1780', // Khmer
    U'\u0E81', // Lao
    U'\u1000', // Burmese
    U'\u12A0', // Ethiopic
    U'\u0F40', // Tibetan
};

/**
 * @brief Deleter calling a C destruction function.
 * @tparam destroy Function releasing the object.
 */
template<auto destroy>
struct Deleter {
    template<typename T>
    /**
     * @brief Releases an object.
     * @tparam T Object type.
     * @param object Object to release.
     */
    void operator()(T *object) const {
        destroy(object);
    }
};

/** @brief Owning pointer to a fontconfig pattern. */
using Pattern = std::unique_ptr<FcPattern, Deleter<FcPatternDestroy>>;
/** @brief Owning pointer to a fontconfig font set. */
using FontSet = std::unique_ptr<FcFontSet, Deleter<FcFontSetDestroy>>;

/**
 * @brief Parses a font.
 * @param[out] info Parsed font, which refers to @p data.
 * @param data Content of the font file.
 * @param index Index of the font in a collection.
 * @return true if the font can be read.
 */
bool open_font(stbtt_fontinfo &info, const void *data, int index) {
    const unsigned char *bytes = static_cast<const unsigned char *>(data);
    const int offset = stbtt_GetFontOffsetForIndex(bytes, index);
    return offset >= 0 && stbtt_InitFont(&info, bytes, offset) != 0;
}

/**
 * @brief Tells whether a font covers a character.
 * @param info Parsed font.
 * @param character Code point.
 * @return true if a glyph exists.
 */
bool has_glyph(const stbtt_fontinfo &info, char32_t character) {
    return stbtt_FindGlyphIndex(&info, static_cast<int>(character)) != 0;
}

/**
 * @brief Returns the line height relative to the em size.
 * @param info Parsed font.
 * @return The ratio.
 */
float height_per_em(const stbtt_fontinfo &info) {
    return stbtt_ScaleForMappingEmToPixels(&info, 1.0f) / stbtt_ScaleForPixelHeight(&info, 1.0f);
}

/**
 * @brief Lists the installed fonts, ordered by preference for the user's language and settings.
 * @return The fonts, or null on failure.
 */
FontSet installed_fonts() {
    const Pattern pattern(FcPatternCreate());
    if(!pattern) return nullptr;
    FcPatternAddString(pattern.get(), FC_FAMILY, reinterpret_cast<const FcChar8 *>("sans-serif"));
    FcPatternAddInteger(pattern.get(), FC_WEIGHT, FC_WEIGHT_REGULAR);
    FcPatternAddInteger(pattern.get(), FC_SLANT, FC_SLANT_ROMAN);
    FcConfigSubstitute(nullptr, pattern.get(), FcMatchPattern);
    FcDefaultSubstitute(pattern.get());

    FcResult result = FcResultMatch;
    return FontSet(FcFontSort(nullptr, pattern.get(), FcFalse, nullptr, &result));
}

/**
 * @brief Tells whether the renderer supports a font. Bitmap and color fonts are not supported.
 * @param font Fontconfig description.
 * @return true for scalable monochrome fonts.
 */
bool is_outline(const FcPattern *font) {
    FcBool scalable = FcFalse, color = FcFalse;
    FcPatternGetBool(font, FC_SCALABLE, 0, &scalable);
    FcPatternGetBool(font, FC_COLOR, 0, &color);
    return scalable && !color;
}
}

FallbackFonts::~FallbackFonts() {
    for(const Mapping &mapping : mappings) {
        munmap(mapping.data, mapping.size);
    }
}

FallbackFonts::Mapping FallbackFonts::map_file(const char *path) {
    const int fd = open(path, O_RDONLY | O_CLOEXEC);
    if(fd == -1) return {};

    Mapping mapping;
    struct stat info{};
    if(fstat(fd, &info) == 0 && info.st_size > 100 && info.st_size <= INT32_MAX) {
        const std::size_t size = static_cast<std::size_t>(info.st_size);
        void *data = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
        if(data != MAP_FAILED) {
            mapping = {data, size};
            mappings.push_back(mapping);
        }
    }
    close(fd);
    return mapping;
}

void FallbackFonts::release_pages() {
    // The mappings are read-only, so that the system reads the pages from the file again if needed. Each access
    // loads the surrounding pages too, which would otherwise add up to a large part of the file.
    for(const Mapping &mapping : mappings) {
        madvise(mapping.data, mapping.size, MADV_DONTNEED);
    }
}

void FallbackFonts::release_after_use() {
    // New glyphs leave the texture waiting for an update.
    const ImTextureData *atlas = ImGui::GetIO().Fonts->TexData;
    if(atlas && atlas->Status != ImTextureStatus_OK) release_pages();
}

void FallbackFonts::merge_into(ImFont *font) {
    stbtt_fontinfo main_font;
    if(!open_font(main_font, font->Sources[0]->FontData, static_cast<int>(font->Sources[0]->FontNo))) return;
    const float main_height = height_per_em(main_font);

    const FontSet installed = installed_fonts();
    if(!installed) return;

    std::map<std::string, Mapping> files; // Avoids mapping a font collection more than once
    std::vector<stbtt_fontinfo> used{main_font};
    std::vector<bool> rejected(static_cast<std::size_t>(installed->nfont), false);

    for(const char32_t sample : samples) {
        if(font->Sources.Size >= max_sources) break;
        if(std::any_of(used.begin(), used.end(), [&](const stbtt_fontinfo &info) { return has_glyph(info, sample); }))
            continue;

        for(int i = 0; i < installed->nfont; ++i) {
            const FcPattern *candidate = installed->fonts[i];
            FcCharSet *characters = nullptr;
            FcChar8 *path = nullptr;
            int index = 0;
            if(rejected[static_cast<std::size_t>(i)] || !is_outline(candidate) ||
               FcPatternGetCharSet(candidate, FC_CHARSET, 0, &characters) != FcResultMatch ||
               !FcCharSetHasChar(characters, sample) ||
               FcPatternGetString(candidate, FC_FILE, 0, &path) != FcResultMatch)
                continue;
            FcPatternGetInteger(candidate, FC_INDEX, 0, &index);
            index &= 0xFFFF; // The upper bits identify the instance of a variable font

            const std::string name = reinterpret_cast<const char *>(path);
            const auto [file, added] = files.try_emplace(name);
            if(added) file->second = map_file(name.c_str());

            stbtt_fontinfo info;
            if(!file->second.data || !open_font(info, file->second.data, index) || !has_glyph(info, sample)) {
                rejected[static_cast<std::size_t>(i)] = true;
                continue;
            }

            ImFontConfig config;
            config.MergeMode = true;
            config.DstFont = font;
            config.FontDataOwnedByAtlas = false;
            config.FontNo = static_cast<ImU32>(index);
            // ImGui scales all fonts to the same line height, which makes characters too small in
            // fonts with large vertical margins. This restores a consistent em size.
            config.ExtraSizeScale = height_per_em(info) / main_height;
            if(ImGui::GetIO().Fonts->AddFontFromMemoryTTF(file->second.data, static_cast<int>(file->second.size), 0.0f,
                                                          &config)) {
                used.push_back(info);
            }
            break;
        }
    }
    release_pages();
}

}
