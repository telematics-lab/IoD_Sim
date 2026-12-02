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

#ifndef EARTH_OCCLUSION_SPECTRUM_FILTER_H
#define EARTH_OCCLUSION_SPECTRUM_FILTER_H

#include "ns3/mobility-model.h"
#include "ns3/spectrum-channel.h"
#include "ns3/spectrum-transmit-filter.h"

namespace ns3
{

/**
 * Drops a transmission towards a receiver when the straight line between the two
 * crosses the Earth, before the channel copies the signal, schedules its reception and
 * runs the (expensive) propagation and fast fading models on it.
 *
 * Without it, every LEO gNB reaches every UE on the planet: the 3GPP NTN models clamp
 * negative elevations to 10 degrees, so a satellite on the other side of the Earth is
 * processed as if it were just above the horizon. Since only a few percent of a LEO
 * constellation is visible from any point, this turns the per-slot cost from
 * O(satellites x terminals) into O(visible links).
 *
 * The check only applies when both ends use a GeocentricMobilityModel; any other pair
 * (e.g. terrestrial scenarios in local cartesian coordinates) is always let through.
 */
class EarthOcclusionSpectrumFilter : public SpectrumTransmitFilter
{
  public:
    static TypeId GetTypeId();

    /**
     * Add an EarthOcclusionSpectrumFilter to the channel, unless it already has one.
     *
     * @param channel the spectrum channel to be filtered
     */
    static void Install(Ptr<SpectrumChannel> channel);

    /**
     * @param a the mobility model of one end of the link
     * @param b the mobility model of the other end of the link
     * @return true if the filter is enabled, both ends are geocentric and the line of sight
     *         between them crosses the Earth
     */
    bool IsOccluded(Ptr<const MobilityModel> a, Ptr<const MobilityModel> b) const;

  private:
    bool DoFilter(Ptr<const SpectrumSignalParameters> params,
                  Ptr<const SpectrumPhy> receiverPhy) override;
    int64_t DoAssignStreams(int64_t stream) override;

    bool m_enabled;  //!< Whether the filter drops anything at all
    double m_margin; //!< Depth [m] below the surface a path must reach to be occluded
};

} // namespace ns3

#endif /* EARTH_OCCLUSION_SPECTRUM_FILTER_H */
