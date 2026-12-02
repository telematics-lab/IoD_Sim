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

#include "earth-occlusion-spectrum-filter.h"

#include "ns3/boolean.h"
#include "ns3/double.h"
#include "ns3/geocentric-mobility-model.h"
#include "ns3/geographic-positions.h"
#include "ns3/log.h"
#include "ns3/spectrum-phy.h"
#include "ns3/spectrum-signal-parameters.h"

#include <algorithm>

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("EarthOcclusionSpectrumFilter");

NS_OBJECT_ENSURE_REGISTERED(EarthOcclusionSpectrumFilter);

TypeId
EarthOcclusionSpectrumFilter::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::EarthOcclusionSpectrumFilter")
            .SetParent<SpectrumTransmitFilter>()
            .SetGroupName("IoDSim")
            .AddConstructor<EarthOcclusionSpectrumFilter>()
            .AddAttribute("Enabled",
                          "Drop transmissions whose line of sight crosses the Earth.",
                          BooleanValue(true),
                          MakeBooleanAccessor(&EarthOcclusionSpectrumFilter::m_enabled),
                          MakeBooleanChecker())
            .AddAttribute("Margin",
                          "How deep [m] below the Earth surface the line of sight must pass "
                          "for the link to be considered occluded. Keeps terminals slightly "
                          "below the geometric horizon, and nearby ground nodes, connected.",
                          DoubleValue(1000.0),
                          MakeDoubleAccessor(&EarthOcclusionSpectrumFilter::m_margin),
                          MakeDoubleChecker<double>(0.0));
    return tid;
}

void
EarthOcclusionSpectrumFilter::Install(Ptr<SpectrumChannel> channel)
{
    for (Ptr<const SpectrumTransmitFilter> p = channel->GetSpectrumTransmitFilter(); p;
         p = p->GetNext())
    {
        if (DynamicCast<const EarthOcclusionSpectrumFilter>(p))
        {
            return;
        }
    }
    channel->AddSpectrumTransmitFilter(CreateObject<EarthOcclusionSpectrumFilter>());
}

bool
EarthOcclusionSpectrumFilter::IsOccluded(Ptr<const MobilityModel> a,
                                         Ptr<const MobilityModel> b) const
{
    if (!m_enabled)
    {
        return false;
    }

    auto aMob = DynamicCast<const GeocentricMobilityModel>(a);
    auto bMob = DynamicCast<const GeocentricMobilityModel>(b);
    if (!aMob || !bMob)
    {
        return false;
    }

    // The semi-minor axis is the smallest radius of any supported spheroid, so on WGS84/GRS80
    // this under-estimates occlusion rather than dropping a visible link.
    const double earthRadius =
        aMob->GetEarthSpheroidType() == GeographicPositions::SPHERE
            ? GeographicPositions::EARTH_SPHERE_RADIUS
            : GeographicPositions::EARTH_SEMIMAJOR_AXIS *
                  (1.0 - GeographicPositions::EARTH_WGS84_FLATTENING);
    const double blockingRadius = earthRadius - m_margin;

    // Closest point of the segment p-q to the Earth center (origin of the geocentric frame)
    const Vector p = aMob->GetPosition(PositionType::GEOCENTRIC);
    const Vector q = bMob->GetPosition(PositionType::GEOCENTRIC);
    const Vector pq = q - p;
    const double pqLength2 = pq * pq;
    if (pqLength2 == 0.0)
    {
        return false;
    }
    const double t = std::clamp(-(p * pq) / pqLength2, 0.0, 1.0);
    const Vector closest(p.x + t * pq.x, p.y + t * pq.y, p.z + t * pq.z);

    const bool occluded = closest.GetLength() < blockingRadius;
    NS_LOG_LOGIC("a " << p << " b " << q << " occluded " << occluded);
    return occluded;
}

bool
EarthOcclusionSpectrumFilter::DoFilter(Ptr<const SpectrumSignalParameters> params,
                                       Ptr<const SpectrumPhy> receiverPhy)
{
    return IsOccluded(params->txPhy->GetMobility(), receiverPhy->GetMobility());
}

int64_t
EarthOcclusionSpectrumFilter::DoAssignStreams(int64_t stream)
{
    return 0;
}

} // namespace ns3
