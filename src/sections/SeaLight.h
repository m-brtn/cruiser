#pragma once

#include "DepartureSea.h"

#include <quench/render/Daylight.h>
#include <glm/gtc/constants.hpp>

namespace demo::departure {

using quench::render::Daylight;
using quench::render::Environment;
using quench::render::daylightFor;
using quench::render::skyDirection;

// Free cruise and the live Conditions view use the same atmosphere and water optics.
struct SeaLight {
    float elevation, azimuth;
    bool night;
    int minute, look, clearLook;
    float grading = .5f;
    bool isles = false, bay = false, nightDeparture = false;
    float eyeHeight = 0, pitch = 0;
    bool coastView = false, strategy = false, tactical = false, flightView = false;
    bool cruiser = false, rescue = false, clearAir = false;
    float shadeExposure = 1, shade = 0;

    // Above a storm the light follows the sea that preceded it.
    int lookUnder(const SkyPreset& sky) const { return stormy(sky) ? look : clearLook; }

    float coastalGrade(const SkyPreset& sky) const {
        if (night || stormy(sky) || sky.id == "mist") return 0.f;
        const auto id = kLooks[std::size_t(lookUnder(sky))].id;
        if (id != "reef" && id != "strait" && !coastView && !cruiser) return 0.f;
        return grading * glm::smoothstep(3.f, 19.f, elevation);
    }

    void waterColour(quench::water::WaterDesc& desc, float murk, const SkyPreset& sky) const {
        const auto& look = kLooks[std::size_t(this->look)];
        // Keep the colour of the volume consistent with the hull bounce.
        // Leave the dedicated clear, silty and underwater looks alone.
        const float grade = look.id == "reef" ? 0.85f : (look.id == "strait" ? 0.69f : 0.f);
        const float amount = coastalGrade(sky) * grade;
        desc.look.absorption = glm::mix(look.absorption, glm::vec3(0.245f, 0.093f, 0.104f), amount) * murk;
        desc.look.scattering = glm::mix(look.scattering, glm::vec3(0.025f, 0.055f, 0.043f), amount) * murk;
        if (isles) {
            // Over the deep each preset turns towards the blue of the open sea, from its own colour in the shallows.
            desc.look.deepAbsorption = glm::mix(glm::vec3(1), glm::vec3(1.f, .62f, .50f), look.clears);
            desc.look.deepScattering = glm::mix(glm::vec3(1), glm::vec3(.16f, .22f, .36f), look.clears);
            desc.look.clearDepths = {4.f, 26.f};
            // Reef has its own offshore calibration here. The map adds to each preset in the same places.
            if (look.id == "reef" && !nightDeparture) {
                desc.look.absorption = glm::vec3(.300f, .070f, .042f) * murk;
                desc.look.scattering = glm::vec3(.0050f, .0150f, .0185f) * murk;
            }
        }
        // Entrained air and suspended sediment shorten the view through the storm sea.
        // Keep the sand visible in the shallows and use the same optics for the hull bounce.
        if (stormy(sky) && look.id == "sound") {
            desc.look.absorption = glm::vec3(.39f, .177f, .159f) * murk;
            desc.look.scattering = glm::vec3(.009f, .026f, .026f) * murk;
        }
    }

    // By day the sun. At night the scene's sun is the moon, where the sun's sliders point (not lower than 8 degrees),
    // over the palette of a sun far under the horizon.
    Daylight palette(const SkyPreset& sky, bool night, glm::vec3 towardSun) const {
        const bool storm = stormy(sky), mist = sky.id == "mist";
        Daylight day = daylightFor(night ? skyDirection(-18.0f, azimuth) : towardSun);
        Environment& e = day.environment;
        if (night) {
            // The moon uses the sun's light slot. The daytime air-mass model would
            // turn that light red at grazing angles, even with no sunset left.
            e.atmosphere = 0.f;
            e.skyHorizon = {0.016f, 0.027f, 0.052f};
            e.fogColor = e.skyHorizon;
            day.sunColor = glm::vec3(0.075f, 0.095f, 0.14f);
            e.sunDisc = glm::vec3(1.5f, 1.65f, 1.9f);
            e.sunAngularRadius = glm::radians(0.8f);
            e.sunGlow = glm::vec3(0.01f, 0.013f, 0.02f);
        }
        e.fogDensity = 0.00009f;
        e.fogFalloff = 0.0015f;
        e.fogMaxAmount = 0.75f;
        e.fogSunScatter = 0.5f;
        if (kLooks[std::size_t(lookUnder(sky))].id == "strait" && !night) {
            e.skyHorizon = {0.45f, 0.68f, 0.95f};
            e.skyZenith = {0.041f, 0.165f, 0.334f};
            e.atmosphere = 0.085f;
            e.fogColor = e.skyHorizon;
            e.fogDensity = 0.00087f;
            e.skyAmbient = {0.29f, 0.33f, 0.35f};
            e.whiteBalance = {1.03f, 0.97f};
            e.exposure = 0.86f;
        }
        // Use the island sky for the free flight over the reef, with the
        // same warm horizon as the boats when the sun is low.
        const bool reefFlight = flightView && !strategy && !night && sky.id == "trades";
        const bool coast = coastView || rescue || reefFlight || nightDeparture;
        if (coast && night && !storm) {
            e.skyHorizon = {0.037f, 0.071f, 0.137f};
            e.skyZenith = {0.006f, 0.016f, 0.049f};
            e.fogColor = {0.055f, 0.085f, 0.141f};
            e.fogDensity = 0.0026f;
            e.skyAmbient = {0.067f, 0.104f, 0.181f};
            e.groundAmbient = {0.024f, 0.029f, 0.05f};
            e.exposure = 1.14f;
        }
        if (coast && !night) {
            e.skyHorizon = {0.37f, 0.58f, 0.97f};
            e.skyZenith = {0.053f, 0.138f, 0.29f};
            e.fogColor = {0.46f, 0.56f, 0.72f};
            e.atmosphere = 0.26f;
            e.fogDensity = 0.00167f;
            e.fogFalloff = 0.003f;
            e.skyAmbient = {0.263f, 0.318f, 0.39f};
            e.whiteBalance = {1.046f, 0.975f};
            const float noon = glm::smoothstep(21.f, 51.f, elevation);
            // The air over the channel stays blue between successive keys even at noon.
            // Use the same height layer on the water and the shoreline.
            e.fogColor = glm::mix(e.fogColor, glm::vec3(0.274f, 0.456f, 0.74f), noon);
            e.fogDensity *= 1.f - 0.32f * noon;
            e.fogMaxAmount += 0.12f * noon;
            e.fogSunScatter *= 1.f - 0.64f * noon;
            e.skyAmbient += noon * glm::vec3(0.042f, 0.085f, 0.144f);
            // Warm bounced light under the canopy and cooler open shadows.
            e.groundAmbient = glm::mix(glm::vec3(0.147f, 0.109f, 0.081f), glm::vec3(0.215f, 0.183f, 0.146f), noon);
            day.sunColor *= glm::mix(glm::vec3(1.12f, 1.016f, 0.89f), glm::vec3(1.055f, 1.016f, 0.976f), noon);
            // The flight camera sees much more bright sky and open water.
            e.exposure = reefFlight ? 0.87f : (0.94f + 0.19f * noon);
            // Warm haze near the horizon while the upper sky still lights the shade blue.
            const float late = 1.f - glm::smoothstep(12.f, 38.f, elevation);
            e.skyHorizon = glm::mix(e.skyHorizon, glm::vec3(1.17f, 1.014f, 0.80f), late);
            e.skyZenith = glm::mix(e.skyZenith, glm::vec3(0.093f, 0.148f, 0.236f), late);
            e.fogColor = glm::mix(e.fogColor, glm::vec3(0.72f, 0.637f, 0.529f), late);
            e.atmosphere *= 1.f - 0.58f * late;
            e.skyAmbient *= 1.f - 0.26f * late;
            day.sunColor *= glm::mix(glm::vec3(1), glm::vec3(1.21f, 1.077f, 0.95f), late);
            // The lens glares by itself (RenderSettings::sunGlare): the air adds a small warm glow around a high sun.
            e.sunGlow *= glm::mix(glm::vec3(1.f), glm::vec3(.44f, .37f, .25f), glm::smoothstep(16.f, 34.f, elevation));
            const float dusk = 1.f - glm::smoothstep(-2.f, 8.f, elevation);
            e.skyHorizon = glm::mix(e.skyHorizon, glm::vec3(0.51f, 0.196f, 0.138f), dusk);
            e.skyZenith = glm::mix(e.skyZenith, glm::vec3(0.022f, 0.026f, 0.079f), dusk);
            e.skyAmbient = glm::mix(e.skyAmbient, glm::vec3(0.092f, 0.098f, 0.154f), dusk);
            e.groundAmbient = glm::mix(e.groundAmbient, glm::vec3(0.036f, 0.039f, 0.065f), dusk);
            e.fogColor = glm::mix(e.fogColor, glm::vec3(0.113f, 0.098f, 0.158f), dusk);
            e.fogDensity += 0.00072f * dusk;
            e.atmosphere *= 1.f - dusk;
            // The golden hour: an orange band low in the west under a sky that keeps its blue, and a small hot sun.
            const float gold = glm::smoothstep(-1.5f, 4.f, elevation) * (1.f - glm::smoothstep(7.f, 19.f, elevation));
            e.skyHorizon = glm::mix(e.skyHorizon, glm::vec3(1.46f, 0.79f, 0.36f), 0.8f * gold);
            e.skyZenith = glm::mix(e.skyZenith, glm::vec3(0.082f, 0.134f, 0.31f), 0.75f * gold);
            e.fogColor = glm::mix(e.fogColor, glm::vec3(0.80f, 0.50f, 0.31f), 0.6f * gold);
            e.sunGlow = glm::mix(e.sunGlow, glm::vec3(3.1f, 1.5f, 0.5f), 0.7f * gold);
            e.sunDisc = glm::mix(e.sunDisc, glm::vec3(26.f, 15.f, 6.5f), gold);
            e.sunAngularRadius = glm::mix(e.sunAngularRadius, glm::radians(0.62f), std::max(gold, dusk));
        }
        if (!coast && !night && !storm) {
            // Quench lets the disc grow to five degrees across at the horizon. Over the open sea too, a low sun
            // is small and hot, and the lens makes the glow around it.
            const float low = 1.f - glm::smoothstep(7.f, 19.f, elevation);
            e.sunDisc =
                glm::mix(e.sunDisc, glm::vec3(26.f, 15.f, 6.5f), low * glm::smoothstep(-1.5f, 4.f, elevation));
            e.sunAngularRadius = glm::mix(e.sunAngularRadius, glm::radians(0.62f), low);
        }
        if (mist) {
            // The layer thins above the treetops. Keep a cooler fill in the
            // shadows while the low sun colours the mist along its bearing.
            e.fogDensity = 0.013f;
            e.fogFalloff = 0.155f;
            e.fogMaxAmount = 1.f;
            e.fogSunScatter = 1.f;
            if (!night) {
                e.skyZenith = {0.079f, 0.15f, 0.27f};
                e.skyHorizon = {0.71f, 0.54f, 0.48f};
                e.atmosphere = 0.16f;
                e.fogColor = {0.29f, 0.356f, 0.43f};
                e.sunAngularRadius = glm::radians(0.72f);
                e.skyAmbient = {0.24f, 0.29f, 0.36f};
                e.exposure = 0.88f;
                // Under a high sun the bank is milk white with blue showing through overhead.
                const float high = glm::smoothstep(11.f, 32.f, elevation);
                e.skyZenith = glm::mix(e.skyZenith, glm::vec3(0.17f, 0.285f, 0.47f), high);
                e.skyHorizon = glm::mix(e.skyHorizon, glm::vec3(0.86f, 0.94f, 1.03f), high);
                e.fogColor = glm::mix(e.fogColor, glm::vec3(0.72f, 0.79f, 0.86f), high);
                e.skyAmbient = glm::mix(e.skyAmbient, glm::vec3(0.40f, 0.46f, 0.53f), high);
                e.sunGlow *= 1.f - 0.6f * high;
            }
        }
        if (storm && !night) {
            // A thick overcast replaces most direct sun with diffuse skylight. Keep a weak key
            // for waves and hulls, with a bright horizon below a much darker cloud base.
            const float light = .085f + .915f * glm::smoothstep(-8.f, 21.f, elevation);
            day.sunColor *= glm::vec3(.15f, .165f, .175f);
            e.sunDisc *= .018f;
            e.sunGlow *= .065f;
            e.skyZenith = light * glm::vec3(.087f, .111f, .137f);
            e.skyHorizon = light * glm::vec3(.34f, .40f, .445f);
            e.skyAmbient = light * glm::vec3(.415f, .48f, .56f);
            e.groundAmbient = light * glm::vec3(.134f, .162f, .179f);
            e.exposure *= 1.18f;
            e.skyGround = e.skyHorizon * .62f;
            e.fogColor = e.skyHorizon;
            e.fogDensity = .0032f;
            e.fogFalloff = .006f;
            e.fogMaxAmount = 1.f;
            e.fogSunScatter = .10f;
            e.atmosphere = .016f;
            e.whiteBalance = glm::vec2(1.f);
        }
        if (storm && night) {
            day.sunColor = {0.56f, 0.76f, 1.04f};
            e.atmosphere = 0.0f;
            e.skyZenith = {0.009f, 0.014f, 0.024f};
            e.skyHorizon = {0.054f, 0.08f, 0.137f};
            e.skyAmbient = {0.11f, 0.19f, 0.32f};
            e.groundAmbient = {0.023f, 0.03f, 0.047f};
            e.sunGlow = {0.13f, 0.19f, 0.28f};
            e.fogColor = e.skyHorizon;
            e.fogDensity = 0.008f;
            e.fogMaxAmount = 1.0f;
            e.fogSunScatter = 0.42f;
            e.exposure = 1.25f;
        }
        if (night) {
            // At a high viewpoint the last water pixels also see below the sky dome.
            e.skyGround = glm::mix(e.fogColor, e.groundAmbient, 0.5f);
        }
        const float grade = night ? 0.f : coastalGrade(sky);
        if (grade > 0.f) {
            e.saturation = 1.f - 0.135f * grade;
            e.whiteBalance *= glm::mix(glm::vec2(1.f), glm::vec2(1.09f, 0.90f), grade);
            e.shadowGain = glm::mix(glm::vec3(1.f), glm::vec3(0.89f, 0.98f, 1.13f), grade);
            e.exposure *= 1.f + 0.16f * grade;
            e.skyZenith *= glm::mix(glm::vec3(1.f), glm::vec3(0.5f, 0.76f, 1.05f), grade);
            e.skyHorizon = glm::mix(e.skyHorizon, glm::vec3(1.18f, 1.18f, 1.21f), grade * 0.38f);
            e.fogColor = glm::mix(e.fogColor, glm::vec3(0.93f, 0.89f, 0.79f), grade * 0.42f);
            e.fogDensity = glm::mix(e.fogDensity, 0.00155f, grade);
        }
        if (isles && (mist || sky.id == "trades" || sky.id == "fair" || sky.id == "clear")) {
            // Keep the open water blue in shade while the sun lights the sand and the cloud tops.
            if (night) {
                e.skyZenith = {.011f, .026f, .080f};
                e.skyHorizon = {.058f, .117f, .215f};
                e.skyAmbient = {.098f, .166f, .265f};
                e.groundAmbient = {.036f, .055f, .080f};
                day.sunColor *= glm::vec3(1.7f, 1.85f, 2.f);
                e.exposure = 1.24f;
            } else if (mist) {
                const float dawn = 1.f - glm::smoothstep(6.f, 18.f, elevation);
                e.skyZenith = glm::mix(e.skyZenith, glm::vec3(.081f, .165f, .38f), dawn);
                e.skyHorizon = glm::mix(e.skyHorizon, glm::vec3(1.38f, .57f, .33f), dawn);
                e.fogColor = glm::mix(e.fogColor, glm::vec3(.44f, .38f, .46f), dawn);
                e.exposure += .13f * dawn;
            } else {
                const float noon = glm::smoothstep(6.f, 26.f, elevation);
                const float low = (1.f - noon) * glm::smoothstep(-8.f, 1.f, elevation);
                e.skyZenith = glm::mix(e.skyZenith, glm::vec3(.017f, .173f, .62f), noon);
                e.skyHorizon = glm::mix(e.skyHorizon, glm::vec3(.34f, .73f, 1.22f), noon);
                e.skyAmbient = glm::mix(e.skyAmbient, glm::vec3(.34f, .47f, .68f), noon);
                e.fogColor = glm::mix(e.fogColor, glm::vec3(.35f, .59f, .87f), noon);
                e.whiteBalance = glm::mix(e.whiteBalance, glm::vec2(1.f, 1.02f), noon);
                e.exposure *= 1.f + .10f * noon + .18f * low;
                e.saturation = glm::mix(e.saturation, 1.075f, noon + low);
                // Light from the western sky reaches the shaded faces after the direct sun drops.
                e.skyAmbient += low * glm::vec3(.15f, .095f, .16f);
                e.skyZenith = glm::mix(e.skyZenith, glm::vec3(.085f, .095f, .32f), low);
                e.skyHorizon = glm::mix(e.skyHorizon, glm::vec3(1.03f, .285f, .32f), low);
            }
        }
        // Above the spray layer, keep the short downward path legible while
        // long sightlines still disappear in rain. Sea mist has its own shallow layer.
        if (!tactical && !mist) {
            // Let the hills and upper floors clear the same shallow layer of spray.
            // The bay's storm bank has its own falloff in seaAir.
            if (!strategy && !(bay && storm)) {
                e.fogFalloff = storm ? (night ? .079f : .058f) : glm::mix(.029f, .021f, sky.precipitation);
            }
            const float altitude = eyeHeight;
            const float flight = glm::smoothstep(12.f, 72.f, altitude);
            const float rain = sky.precipitation * (sky.temperature <= 0.f ? .00165f : .00115f);
            const float haze = (night ? .00048f : .00016f) + .00077f * sky.coverage + rain;
            const float density = storm ? (night ? .0036f : .0032f) : haze;
            e.fogDensity = glm::mix(e.fogDensity, density, flight);
            e.fogFalloff = glm::mix(e.fogFalloff, storm ? .017f : .009f, flight);
            if (reefFlight) {
                // A long view across the channel still passes through moist air
                // above the spray. Use the current sky's extinction and colour.
                const float above = glm::smoothstep(24.f, 175.f, altitude);
                e.fogDensity *= 1.f + .2f * above;
                e.fogFalloff = glm::mix(e.fogFalloff, .0055f, above);
            }
            if (night && !storm) {
                // Retain diffuse skylight on unlit islands, even outside the coastal camera presets.
                e.skyAmbient = glm::mix(e.skyAmbient, glm::max(e.skyAmbient, glm::vec3(.060f, .092f, .15f)), flight);
                e.fogColor = glm::mix(e.fogColor, glm::max(e.fogColor, glm::vec3(.032f, .05f, .09f)), flight);
            } else if (!night && !storm) {
                // White roofs and a solid stratus deck otherwise clip together in the aerial view.
                const float cover = glm::smoothstep(.6f, 1.f, sky.coverage);
                e.exposure *= 1.f - flight * cover * (sky.temperature <= 0.f ? .34f : .14f);
            }
        }
        // The renderer's adaptation stops well before a wood does: about a tenth of the daylight reaches its floor.
        if (!night) e.exposure *= glm::mix(1.f, shadeExposure, shade);
        // Below the horizon lies the sea, not pale ground: hulls and glass that look down mirror a dark
        // green with a little of the sky on it.
        const glm::vec3 down = e.skyAmbient + day.sunColor * (std::max(towardSun.y, 0.f) / glm::pi<float>());
        e.skyGround = down * glm::vec3(.041f, .185f, .213f) + .06f * e.skyHorizon;
        return day;
    }

    // Keep the stars and the lunar disc in sync with the current daylight palette.
    template <class Env>
    void nightSky(Env& e, const SkyPreset& sky) const {
        if constexpr (requires {
                          e.moonDisc;
                          e.starIntensity;
                      }) {
            e.moonDisc = night;
            const float dusk = (minute >= 0 || rescue) ? glm::smoothstep(3.f, 9.f, -elevation) : 0.f;
            e.starIntensity = (stormy(sky) ? 0.14f : 1.f) * (night ? 1.f : dusk);
        }
    }

    // How far the sky over the sea has gone over to its sunset colours: 0 by day, 1 with the sun just over the horizon and
    // below it. Storms have a light of their own, and the mist keeps its low golden sun to the last.
    float sunset(const SkyPreset& sky) const {
        if (night || stormy(sky)) return 0.f;
        return 1.f - (sky.id == "mist" ? glm::smoothstep(0.f, 4.f, elevation) : glm::smoothstep(3.f, 10.5f, elevation));
    }

    // The moist air over a warm sea: on both sides of the horizon a glowing band, golden under a low sun, in place of
    // a hard line. It belongs to fair weather; a closing cover greys it, storms and sea mist have their own air.
    // `out`: how far the camera is over the clouds (lightOf); what is grey under them is clean there.
    void seaAir(Environment& e, const glm::vec3& sun, const SkyPreset& sky, float out) const {
        const bool storm = stormy(sky);
        if (storm && bay) {
            // A hill in the rain is never brighter than the cloud behind it, and its top stands above the spray. By night
            // too: with the horizon's glow in front of it the whole island was one pale cut-out before the dark bank.
            // Where the clock runs it goes over in the twilight.
            const float dark = night                       ? 1.f
                               : minute >= 0 || rescue ? glm::smoothstep(0.f, 9.f, -elevation)
                                                           : 0.f;
            e.fogDensity *= glm::mix(.25f, .12f, dark);
            e.fogFalloff = std::max(e.fogFalloff, .009f);
            e.fogColor *= glm::mix(.62f, .45f, dark);
        }
        if (storm) return;
        // The bank of sea mist is a few metres deep. The air over it is as moist as on any other morning, or the hills
        // that rise out of it stand there harder and darker than in clear weather.
        const bool bank = sky.id == "mist";
        const float cover = glm::smoothstep(.45f, .95f, sky.coverage) * (1.f - out);
        const float wet = sky.precipitation * (1.f - out);
        const float height = std::sin(glm::radians(std::max(elevation, 0.f)));
        // Nearly white by day, a little brighter than a white wall in the sun; a low sun gilds it by its own colour.
        // Around sunset the glow over the horizon does (Environment::twilight), on the sun's side alone.
        const float set = sunset(sky);
        const glm::vec3 bright = sun * ((.25f + .23f * height) * (1.f - .88f * set)) * glm::vec3(.98f, 1.03f, .91f) +
                                 glm::mix(e.skyAmbient * .30f, e.skyHorizon * .68f, set);
        const glm::vec3 grey = e.skyAmbient * glm::vec3(1.42f, 1.36f, 1.30f);
        e.hazeColor = night ? glm::max(e.fogColor, e.skyHorizon) * .8f : glm::mix(bright, grey, cover);
        e.hazeHeight = 950.f;
        e.hazeDensity = (night ? 2.4e-5f : 5.4e-5f) * (1.f + 1.5f * wet);
        // A sun that has set shines through it no more; what is left comes from the whole sky.
        e.hazeForward = .30f * (1.f - cover) * (1.f - set * glm::smoothstep(-1.f, 5.f, -elevation));
        if (bank) {
            // Vapour that has risen from the bank, as deep as the lower hills, in the colours of the bank and of the
            // morning over it.
            if (!night) e.hazeColor = glm::mix(e.fogColor, e.skyHorizon, .4f);
            e.hazeForward = .08f;
            e.hazeHeight = 150.f;
            e.hazeDensity = night ? 1.2e-4f : 2.2e-4f;
            if (clearAir) e.fogDensity = e.hazeDensity = 0.f;
            return;
        }
        if (isles && !strategy && (sky.id == "trades" || sky.id == "fair" || sky.id == "clear")) {
            // Morning fog sits over the water. Quench integrates the layer along the
            // sightline, so lifting the camera must not thin the bank itself.
            const float hour = float((minute >= 0 ? minute : clockMinute(night, elevation, azimuth))) / 60.f;
            const float morning = glm::smoothstep(5.f, 6.f, hour) * (1.f - glm::smoothstep(6.5f, 7.5f, hour));
            e.fogDensity = glm::mix(.000078f, .00078f, morning);
            e.fogFalloff = .011f;
        } else {
            const float high = glm::smoothstep(20.f, 120.f, eyeHeight);
            e.fogDensity *= glm::mix(.78f, .30f, high);
        }
        if (clearAir) e.fogDensity = e.hazeDensity = 0.f;
    }

    // The light of a weather at the camera. `out`: how far the camera is over its clouds, where the last of the sun is seen
    // whatever the cover.
    Daylight lightOf(const SkyPreset& sky, glm::vec3 towardSun, float out) const {
        auto day = palette(sky, night, towardSun);
        auto& e = day.environment;
        // Let the sky and indirect light pass through twilight before changing the shadow direction.
        if ((minute >= 0 || rescue) && !night && elevation < 0.f) {
            const float t = glm::smoothstep(0.f, 9.f, -elevation);
            const auto moon = palette(sky, true, towardSun).environment;
            const auto blend = [&](auto member) { e.*member = glm::mix(e.*member, moon.*member, t); };
            blend(&Environment::skyHorizon);
            blend(&Environment::skyGround);
            blend(&Environment::skyZenith);
            blend(&Environment::fogColor);
            blend(&Environment::fogDensity);
            blend(&Environment::fogFalloff);
            blend(&Environment::fogMaxAmount);
            blend(&Environment::fogSunScatter);
            blend(&Environment::skyAmbient);
            blend(&Environment::groundAmbient);
            blend(&Environment::exposure);
            blend(&Environment::whiteBalance);
            blend(&Environment::atmosphere);
        } else if (minute >= 0 && night) {
            const float rise = glm::smoothstep(8.f + 18.f * 9.f / 68.f, 13.f, elevation);
            day.sunColor *= rise;
            e.sunGlow *= rise;
            e.sunDisc *= rise;
        }
        // Around sunset the gradient holds the blue of the sky alone, and Quench adds the light that stays over the
        // horizon under the sun: orange, gold above it, a rose band on the far side.
        if (const float set = sunset(sky); set > 0.f) {
            const float down = glm::smoothstep(0.f, 9.f, -elevation);
            // The band over the horizon outlasts the colours above it, until the night's own palette takes over.
            const float left = glm::mix(.17f, .97f, glm::smoothstep(-6.5f, 1.5f, elevation)) *
                               glm::smoothstep(-9.f, -7.5f, elevation);
            const auto toward = [&](glm::vec3& colour, glm::vec3 dusk, glm::vec3 night) {
                colour = glm::mix(colour, glm::mix(dusk, night, down), set);
            };
            toward(e.skyHorizon, {.170f, .215f, .315f}, {.037f, .071f, .137f});
            toward(e.skyZenith, {.036f, .086f, .210f}, {.006f, .016f, .049f});
            toward(e.fogColor, {.125f, .150f, .210f}, {.055f, .085f, .141f});
            toward(e.skyAmbient, {.108f, .122f, .172f}, {.067f, .104f, .181f});
            e.twilight = glm::mix(glm::vec3(1.26f, 1.05f, .92f), glm::vec3(1.18f, .80f, .56f),
                                  glm::smoothstep(1.f, 5.f, -elevation)) *
                         (set * left * (1.f - glm::smoothstep(.45f, .95f, sky.coverage) * (1.f - out)));
            e.sunGlow = glm::mix(e.sunGlow, glm::vec3(1.7f, .74f, .24f) * glm::smoothstep(-4.f, 1.f, elevation), set);
            e.atmosphere *= 1.f - set;
        }
        // Quench samples the horizon along the view azimuth for atmospheric
        // haze. Seen from above, that projects the low sun into a bright
        // spoke at the nadir. Fade the horizon tint as the chart looks down,
        // keeping the underlying height fog and direct water glints.
        if (!night) {
            const float high = strategy ? 1.f : glm::smoothstep(12.f, 72.f, eyeHeight);
            const float overhead = glm::smoothstep(glm::radians(24.f), glm::radians(62.f), pitch);
            const float lowSun = 1.f - glm::smoothstep(18.f, 36.f, elevation);
            e.atmosphere *= 1.f - high * overhead * lowSun;
        }
        // The higher the camera, the less air there is left over it to glow. The sky turns a deep blue, before which the
        // clouds stand white, and its pale band sinks to the horizon.
        if (!night && !tactical) {
            const float over = std::max(eyeHeight - 300.f, 0.f);
            const float air = std::exp(-over / 8000.f), day = 1.f - .5f * sunset(sky);
            e.skyZenith *= glm::mix(glm::vec3(1), glm::pow(glm::vec3(air), glm::vec3(1.35f, 1.05f, .70f)), day);
            e.skyHorizon *= glm::mix(glm::vec3(1), glm::pow(glm::vec3(air), glm::vec3(.85f, .25f, .10f)), day);
        }
        seaAir(e, day.sunColor, sky, out);
        nightSky(e, sky);
        return day;
    }
};

} // namespace demo::departure
