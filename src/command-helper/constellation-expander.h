/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * Copyright (C) 2018-2026 The IoD_Sim Authors.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#ifndef CONSTELLATION_EXPANDER_H
#define CONSTELLATION_EXPANDER_H

#include <ns3/log.h>

#include <rapidyyjson/document.h>
#include <string>
#include <vector>

namespace ns3
{
/**
 * \brief Helper class to expand constellation definitions into individual satellite
 * configurations.
 *
 * This class provides utilities to process the special "!constellation" parameter in leo-sats
 * JSON configurations and expand them into multiple individual satellite configurations based
 * on different distribution patterns (file, uniform-orbits, one).
 */
class ConstellationExpander
{
  public:
    /**
     * \brief Check if a satellite configuration contains a constellation parameter.
     * \param satelliteConfig The JSON value representing a satellite configuration
     * \return true if the configuration has a "!constellation" member, false otherwise
     */
    static bool HasConstellationParameter(const rapidyyjson::Value& satelliteConfig);

    /**
     * \brief Expand a constellation definition into individual satellite configurations.
     * \param templateSat The JSON value containing the constellation template
     * \param scenarioPath The base path for resolving relative file paths
     * \param allocator The JSON allocator to use for creating values
     * \return A vector of JSON values, each representing an individual satellite configuration
     */
    static std::vector<rapidyyjson::Value> ExpandConstellation(
        const rapidyyjson::Value& templateSat,
        const std::string& scenarioPath,
        rapidyyjson::Document::AllocatorType& allocator,
        const rapidyyjson::Value* globalOrigin = nullptr);

  private:
    /**
     * \brief The (longitude, offset) pair that places a satellite over a given point of the
     * Earth at simulation time 0.
     *
     * It acts as the zero of the orbital grid: the per-orbit longitude spacing and the
     * per-satellite in-plane spacing are added on top of it.
     */
    struct OrbitAnchor
    {
        double longitude = 0.0; //!< GeoLeoOrbitMobility "Longitude" attribute, in degrees
        double offset = 0.0;    //!< GeoLeoOrbitMobility "Offset" attribute, in degrees
    };

    /**
     * \brief Resolve the orbital anchor of a constellation from its origin definition.
     *
     * Inverts the GeoLeoOrbitMobility placement equations so that a satellite carrying the
     * returned attributes sits exactly over the origin at simulation time 0. A null or empty
     * origin yields the neutral anchor (0, 0), i.e. the historical placement.
     *
     * \param origin The "origin" object, or nullptr when none is defined
     * \param inclinationDeg Inclination of the orbital plane, in degrees
     * \param retrograde Whether the orbit is flown against the Earth rotation
     * \return The anchor to add to every satellite of that orbital plane
     */
    static OrbitAnchor ResolveAnchor(const rapidyyjson::Value* origin,
                                     double inclinationDeg,
                                     bool retrograde);

    /**
     * \brief Pick the origin definition that applies at one level of the configuration.
     *
     * Origins nest: an orbit block's "origin" shadows its "!constellation" one, which in turn
     * shadows the scenario-wide one. Each call resolves one step of that chain.
     *
     * \param definition The object that may carry its own "origin" (a "!constellation" block,
     *                   or one of its orbit definitions)
     * \param inherited The origin inherited from the enclosing level, or nullptr
     * \return The applicable origin object, or nullptr when none is defined
     */
    static const rapidyyjson::Value* SelectOrigin(const rapidyyjson::Value& definition,
                                                  const rapidyyjson::Value* inherited);

    /**
     * \brief Expand constellation from TLE/TSE file(s).
     * \param constellationDef The "!constellation" object definition
     * \param templateSat The template satellite configuration (without constellation parameter)
     * \param scenarioPath The base path for resolving relative file paths
     * \param allocator The JSON allocator to use for creating values
     * \return A vector of satellite configurations, one per TLE entry
     */
    static std::vector<rapidyyjson::Value> ExpandFromFile(
        const rapidyyjson::Value& constellationDef,
        const rapidyyjson::Value& templateSat,
        const std::string& scenarioPath,
        rapidyyjson::Document::AllocatorType& allocator);

    /**
     * \brief Expand constellation with uniform orbital distribution.
     * \param constellationDef The "!constellation" object definition
     * \param templateSat The template satellite configuration (without constellation parameter)
     * \param allocator The JSON allocator to use for creating values
     * \param origin The origin object anchoring the constellation, or nullptr
     * \return A vector of satellite configurations distributed uniformly across orbits
     */
    static std::vector<rapidyyjson::Value> ExpandUniformOrbits(
        const rapidyyjson::Value& constellationDef,
        const rapidyyjson::Value& templateSat,
        rapidyyjson::Document::AllocatorType& allocator,
        const rapidyyjson::Value* origin);

    /**
     * \brief Create a single satellite configuration.
     * \param constellationDef The "!constellation" object definition
     * \param templateSat The template satellite configuration (without constellation parameter)
     * \param allocator The JSON allocator to use for creating values
     * \param origin The origin object anchoring the satellite, or nullptr
     * \return A vector containing a single satellite configuration
     */
    static std::vector<rapidyyjson::Value> ExpandSingleSat(
        const rapidyyjson::Value& constellationDef,
        const rapidyyjson::Value& templateSat,
        rapidyyjson::Document::AllocatorType& allocator,
        const rapidyyjson::Value* origin);

    /**
     * \brief Create a copy of the template satellite without the constellation parameter.
     * \param templateSat The original template satellite configuration
     * \param allocator The JSON allocator to use for creating the copy
     * \return A JSON value that is a deep copy of templateSat without "!constellation"
     */
    static rapidyyjson::Value CreateSatelliteTemplate(
        const rapidyyjson::Value& templateSat,
        rapidyyjson::Document::AllocatorType& allocator);

    /**
     * \brief Create GeoLeoOrbitMobility attributes from orbital parameters.
     * \param altitude Altitude in kilometers
     * \param inclination Inclination in degrees
     * \param longitude Longitude in degrees
     * \param offset Offset in degrees
     * \param retrograde Whether the orbit is retrograde
     * \param allocator The JSON allocator to use
     * \return A JSON array of mobility model attributes
     */
    static rapidyyjson::Value CreateMobilityAttributes(
        double altitude,
        double inclination,
        double longitude,
        double offset,
        bool retrograde,
        rapidyyjson::Document::AllocatorType& allocator);

    /**
     * \brief Create GeoLeoOrbitMobility attributes from TLE parameters.
     * \param tle1 TLE Line 1
     * \param tle2 TLE Line 2
     * \param sgp4Epoch SGP4 Epoch string
     * \param allocator The JSON allocator to use
     * \return A JSON array of mobility model attributes
     */
    static rapidyyjson::Value CreateMobilityAttributes(
        const std::string& tle1,
        const std::string& tle2,
        const std::string& sgp4Epoch,
        rapidyyjson::Document::AllocatorType& allocator);
};

} // namespace ns3

#endif /* CONSTELLATION_EXPANDER_H */
