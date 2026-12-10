// FASER — factory presets by trockenmoos
#include "PluginProcessor.h"

namespace fa
{
const std::vector<FactoryPreset>& factoryPresets()
{
    using namespace pid;
    static const std::vector<FactoryPreset> presets {
        // ---------------------------------------------------------------- Spielbar
        { "Erstes Blatt", "Spielbar", "gen:Hadern", {} },
        { "Hadernharfe", "Spielbar", "gen:Hadern",
          { { shape, 0 }, { dir, 0 }, { speed, 0.3f }, { width, 10 }, { tone, 0.7f }, { wave, 0.85f }, { noise, 0.12f },
            { crackle, 0.2f }, { att, 0.004f }, { dec, 0.8f }, { sus, 0.25f }, { rel, 0.9f }, { cutoff, 6500 },
            { room, 0.45f }, { mix, 0.2f }, { vel, 0.85f }, { gain, 0.0f } } },
        { U ("Geripptes Klavier"), "Spielbar", "gen:Gerippt",
          { { shape, 0 }, { dir, 90 }, { speed, 0.35f }, { width, 16 }, { tone, 0.55f }, { att, 0.002f }, { dec, 1.6f },
            { sus, 0.15f }, { rel, 1.2f }, { noise, 0.15f }, { colour, 0.7f }, { crackle, 0.15f }, { cutoff, 9000 },
            { vel, 0.9f }, { mix, 0.22f }, { gain, 0.0f } } },
        { "Kozo-Bogen", "Spielbar", "gen:Kozo",
          { { shape, 3 }, { follow, 0.9f }, { width, 40 }, { speed, 0.5f }, { tone, 0.4f }, { att, 0.35f }, { sus, 0.8f },
            { rel, 1.8f }, { noise, 0.25f }, { colour, 0.35f }, { crackle, 0.15f }, { glide, 0.08f }, { mix, 0.3f } } },
        { U ("Löschblatt-Bass"), "Spielbar", "gen:Loeschkarton",
          { { width, 6 }, { tone, 0.9f }, { wave, 1.0f }, { noise, 0.1f }, { colour, 0.2f }, { crackle, 0.1f },
            { att, 0.004f }, { dec, 0.6f }, { sus, 0.6f }, { rel, 0.3f }, { cutoff, 1800 }, { reso, 0.35f },
            { grain, 0.5f }, { mix, 0.06f }, { spread, 0.2f } } },
        { U ("Moosbütten-Lead"), "Spielbar", "gen:Trockenmoos",
          { { shape, 0 }, { dir, 20 }, { width, 22 }, { tone, 0.6f }, { glide, 0.12f }, { cutoff, 5000 }, { reso, 0.4f },
            { grain, 0.4f }, { crackle, 0.3f }, { density, 0.4f }, { att, 0.01f }, { sus, 0.75f }, { rel, 0.6f } } },

        // ---------------------------------------------------------------- Flächen
        { "Gegenlicht", U ("Flächen"), "gen:Kozo",
          { { backlight, 1 }, { shape, 2 }, { speed, 0.55f }, { width, 60 }, { tone, 0.45f }, { att, 1.8f }, { dec, 3.0f },
            { sus, 0.85f }, { rel, 5.0f }, { noise, 0.35f }, { colour, 0.3f }, { crackle, 0.3f }, { density, 0.75f }, { room, 0.85f },
            { mix, 0.45f }, { spread, 0.9f }, { cutoff, 6000 }, { gain, -7.0f } } },
        { U ("Bütten im Nebel"), U ("Flächen"), "gen:Hadern",
          { { shape, 1 }, { width, 90 }, { tone, 0.3f }, { att, 2.5f }, { sus, 0.9f }, { rel, 6.0f }, { cutoff, 3000 },
            { noise, 0.4f }, { colour, 0.25f }, { crackle, 0.1f }, { mix, 0.5f }, { room, 0.9f }, { spread, 0.8f },
            { gain, -7.0f } } },
        { U ("Blütenblätter"), U ("Flächen"), "gen:Blueten",
          { { shape, 3 }, { follow, 0.6f }, { width, 34 }, { tone, 0.5f }, { att, 1.2f }, { sus, 0.85f }, { rel, 4.0f },
            { crackle, 0.45f }, { density, 0.55f }, { noise, 0.2f }, { mix, 0.4f }, { room, 0.75f } } },
        { "Wasserzeichen", U ("Flächen"), "gen:Gerippt",
          { { backlight, 1 }, { shape, 0 }, { dir, 0 }, { speed, 0.25f }, { width, 120 }, { tone, 0.35f }, { att, 2.0f },
            { sus, 0.9f }, { rel, 5.0f }, { noise, 0.3f }, { colour, 0.4f }, { crackle, 0.12f }, { mix, 0.45f },
            { room, 0.85f }, { cutoff, 5000 }, { gain, -7.0f } } },
        { U ("Glück (Tusche)"), U ("Flächen"), "draw:01_Glueck.jpg",
          { { shape, 2 }, { speed, 0.4f }, { width, 50 }, { att, 1.5f }, { sus, 0.85f }, { rel, 4.0f }, { tone, 0.5f },
            { crackle, 0.3f }, { mix, 0.4f }, { room, 0.8f }, { cutoff, 5500 }, { gain, -7.0f } } },

        // ---------------------------------------------------------------- Texturen
        { "Faserlauf", "Texturen", "gen:Kozo",
          { { shape, 3 }, { follow, 1.0f }, { speed, 0.7f }, { width, 28 }, { wave, 0.45f }, { noise, 0.6f }, { colour, 0.55f },
            { crackle, 0.5f }, { density, 0.6f }, { att, 0.6f }, { sus, 0.85f }, { rel, 3.0f }, { mix, 0.3f } } },
        { "Strudel lesen", "Texturen", "draw:04_Strudel.jpg",
          { { shape, 2 }, { speed, 0.55f }, { width, 24 }, { wave, 0.55f }, { noise, 0.4f }, { crackle, 0.55f },
            { density, 0.5f }, { att, 0.8f }, { sus, 0.85f }, { rel, 3.0f }, { mix, 0.35f } } },
        { "Synapse", "Texturen", "draw:03_Synapse.jpg",
          { { shape, 3 }, { follow, 0.8f }, { width, 18 }, { tone, 0.35f }, { crackle, 0.6f }, { density, 0.7f },
            { noise, 0.3f }, { att, 0.3f }, { rel, 2.5f }, { mix, 0.3f } } },
        { "Halt am Knoten", "Texturen", "gen:Trockenmoos",
          { { hold, 1 }, { width, 40 }, { wave, 0.4f }, { noise, 0.55f }, { colour, 0.7f }, { crackle, 0.7f }, { density, 0.8f },
            { att, 0.4f }, { sus, 0.9f }, { rel, 3.0f }, { mix, 0.3f } } },

        // ---------------------------------------------------------------- Knistern & Rauschen
        { "Altes Papier", "Knistern & Rauschen", "gen:Hadern",
          { { wave, 0.15f }, { tone, 0.8f }, { noise, 0.45f }, { colour, 0.45f }, { crackle, 0.85f }, { density, 0.65f },
            { att, 0.2f }, { sus, 1.0f }, { rel, 2.0f }, { cutoff, 9000 }, { grain, 0.4f } } },
        { U ("Löschkarton reiben"), "Knistern & Rauschen", "gen:Loeschkarton",
          { { wave, 0.0f }, { noise, 1.0f }, { colour, 0.5f }, { crackle, 0.4f }, { density, 0.5f }, { att, 0.05f },
            { dec, 0.5f }, { sus, 0.8f }, { rel, 0.6f }, { vel, 1.0f }, { mix, 0.15f } } },
        { "Moos knistert", "Knistern & Rauschen", "gen:Trockenmoos",
          { { wave, 0.1f }, { noise, 0.15f }, { colour, 0.8f }, { crackle, 1.0f }, { density, 0.9f }, { att, 0.01f },
            { sus, 1.0f }, { rel, 1.5f }, { spread, 1.0f }, { mix, 0.3f } } },
    };
    return presets;
}
}
