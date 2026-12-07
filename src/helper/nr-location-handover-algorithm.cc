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

#include "nr-location-handover-algorithm.h"

#include "../scenario.h"

#include <ns3/double.h>
#include <ns3/enum.h>
#include <ns3/geocentric-mobility-model.h>
#include <ns3/log.h>
#include <ns3/node-list.h>
#include <ns3/nr-common.h>
#include <ns3/nr-gnb-rrc.h>
#include <ns3/pointer.h>
#include <ns3/simulator.h>

#include <cmath>
#include <limits>

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("NrLocationHandoverAlgorithm");

NS_OBJECT_ENSURE_REGISTERED(NrLocationHandoverAlgorithm);

namespace
{

/// Period of the A3 reports while the event holds
const Time A3_REPORT_INTERVAL = MilliSeconds(240);

/// An A3 report not refreshed for this long is stale: the UE left the event without telling
const Time A3_REPORT_VALIDITY = A3_REPORT_INTERVAL * 1.5;

/**
 * @param mob a mobility model
 * @return its position, geocentric if it is a geocentric model
 */
Vector
GetGeocentricPosition(Ptr<const MobilityModel> mob)
{
    if (auto geo = DynamicCast<const GeocentricMobilityModel>(mob))
    {
        return geo->GetPosition(PositionType::GEOCENTRIC);
    }
    return mob->GetPosition();
}

} // namespace

NrLocationHandoverAlgorithm::Provider::Provider(NrLocationHandoverAlgorithm* algorithm)
    : m_algorithm(algorithm)
{
}

void
NrLocationHandoverAlgorithm::Provider::ReportUeMeas(uint16_t rnti,
                                                    NrRrcSap::MeasResults measResults)
{
    m_algorithm->DoReportUeMeas(rnti, measResults);
}

TypeId
NrLocationHandoverAlgorithm::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::NrLocationHandoverAlgorithm")
            .SetParent<NrHandoverAlgorithm>()
            .SetGroupName("Nr")
            .AddConstructor<NrLocationHandoverAlgorithm>()
            .AddAttribute("Mode",
                          "Conditions triggering the handover: event D1 alone (location), or "
                          "event D1 and event A3 on the same candidate (location+rsrp).",
                          EnumValue(LOCATION),
                          MakeEnumAccessor<Mode>(&NrLocationHandoverAlgorithm::m_mode),
                          MakeEnumChecker(LOCATION, "location", LOCATION_AND_RSRP, "location+rsrp"))
            .AddAttribute("ReferenceLocation",
                          "Reference location of a cell: where its antenna boresight meets the "
                          "Earth (beam-center), or the point below the gNB (nadir).",
                          EnumValue(BEAM_CENTER),
                          MakeEnumAccessor<ReferenceLocationType>(
                              &NrLocationHandoverAlgorithm::m_referenceLocation),
                          MakeEnumChecker(BEAM_CENTER, "beam-center", NADIR, "nadir"))
            .AddAttribute("DistanceThreshFromReference1",
                          "Thresh1 of event D1 [m]: the UE must be farther than this from the "
                          "reference location of the serving cell.",
                          DoubleValue(0.0),
                          MakeDoubleAccessor(&NrLocationHandoverAlgorithm::m_thresh1),
                          MakeDoubleChecker<double>(0.0))
            .AddAttribute("DistanceThreshFromReference2",
                          "Thresh2 of event D1 [m]: the UE must be closer than this to the "
                          "reference location of the candidate cell.",
                          DoubleValue(std::numeric_limits<double>::max()),
                          MakeDoubleAccessor(&NrLocationHandoverAlgorithm::m_thresh2),
                          MakeDoubleChecker<double>(0.0))
            .AddAttribute("HysteresisLocation",
                          "Hysteresis of event D1 [m].",
                          DoubleValue(0.0),
                          MakeDoubleAccessor(&NrLocationHandoverAlgorithm::m_hysteresisLocation),
                          MakeDoubleChecker<double>(0.0))
            .AddAttribute("TimeToTrigger",
                          "Time during which the condition of event D1 must hold.",
                          TimeValue(MilliSeconds(256)),
                          MakeTimeAccessor(&NrLocationHandoverAlgorithm::m_timeToTrigger),
                          MakeTimeChecker(Seconds(0)))
            .AddAttribute("EvaluationPeriod",
                          "How often the condition of event D1 is evaluated, i.e. the period at "
                          "which the UE location is known.",
                          TimeValue(MilliSeconds(100)),
                          MakeTimeAccessor(&NrLocationHandoverAlgorithm::m_evaluationPeriod),
                          MakeTimeChecker(MilliSeconds(1)))
            .AddAttribute("A3Hysteresis",
                          "Hysteresis of event A3 [dB], used in location+rsrp mode. A negative "
                          "value is applied as the A3 offset instead.",
                          DoubleValue(3.0),
                          MakeDoubleAccessor(&NrLocationHandoverAlgorithm::m_a3HysteresisDb),
                          MakeDoubleChecker<double>(-15.0, 15.0))
            .AddAttribute("A3TimeToTrigger",
                          "Time to trigger of event A3, used in location+rsrp mode.",
                          TimeValue(MilliSeconds(256)),
                          MakeTimeAccessor(&NrLocationHandoverAlgorithm::m_a3TimeToTrigger),
                          MakeTimeChecker(Seconds(0)));
    return tid;
}

NrLocationHandoverAlgorithm::NrLocationHandoverAlgorithm()
    : m_handoverManagementSapUser(nullptr),
      m_handoverManagementSapProvider(new Provider(this)),
      m_mode(LOCATION),
      m_referenceLocation(BEAM_CENTER),
      m_thresh1(0.0),
      m_thresh2(std::numeric_limits<double>::max()),
      m_hysteresisLocation(0.0),
      m_timeToTrigger(MilliSeconds(256)),
      m_evaluationPeriod(MilliSeconds(100)),
      m_a3HysteresisDb(3.0),
      m_a3TimeToTrigger(MilliSeconds(256)),
      m_occlusion(CreateObject<EarthOcclusionSpectrumFilter>())
{
    NS_LOG_FUNCTION(this);
}

NrLocationHandoverAlgorithm::~NrLocationHandoverAlgorithm()
{
    NS_LOG_FUNCTION(this);
}

void
NrLocationHandoverAlgorithm::SetNrHandoverManagementSapUser(NrHandoverManagementSapUser* s)
{
    m_handoverManagementSapUser = s;
}

NrHandoverManagementSapProvider*
NrLocationHandoverAlgorithm::GetNrHandoverManagementSapProvider()
{
    return m_handoverManagementSapProvider;
}

void
NrLocationHandoverAlgorithm::DoInitialize()
{
    NS_LOG_FUNCTION(this);

    if (m_mode == LOCATION_AND_RSRP)
    {
        NrRrcSap::ReportConfigEutra reportConfig;
        reportConfig.eventId = NrRrcSap::ReportConfigEutra::EVENT_A3;
        if (m_a3HysteresisDb >= 0.0)
        {
            reportConfig.hysteresis =
                nr::EutranMeasurementMapping::ActualHysteresis2IeValue(m_a3HysteresisDb);
        }
        else
        {
            reportConfig.a3Offset =
                nr::EutranMeasurementMapping::ActualA3Offset2IeValue(m_a3HysteresisDb);
        }
        reportConfig.timeToTrigger = m_a3TimeToTrigger.GetMilliSeconds();
        reportConfig.triggerQuantity = NrRrcSap::ReportConfigEutra::RSRP;
        // Report the leaving too, so a candidate stops being eligible as soon as it is no
        // longer better than the serving cell
        reportConfig.reportOnLeave = true;
        reportConfig.reportInterval = NrRrcSap::ReportConfigEutra::MS240;
        m_measIds = m_handoverManagementSapUser->AddUeMeasReportConfigForHandover(reportConfig);
    }

    m_evaluationEvent = Simulator::Schedule(m_evaluationPeriod,
                                            &NrLocationHandoverAlgorithm::PeriodicEvaluation,
                                            this);

    NrHandoverAlgorithm::DoInitialize();
}

void
NrLocationHandoverAlgorithm::DoDispose()
{
    NS_LOG_FUNCTION(this);
    m_evaluationEvent.Cancel();
    delete m_handoverManagementSapProvider;
    m_handoverManagementSapProvider = nullptr;
    m_handoverManagementSapUser = nullptr;
    m_servingGnb = nullptr;
    m_candidateGnbs.clear();
    m_ueByImsi.clear();
    m_ueStates.clear();
    m_occlusion = nullptr;
    NrHandoverAlgorithm::DoDispose();
}

void
NrLocationHandoverAlgorithm::DoReportUeMeas(uint16_t rnti, NrRrcSap::MeasResults measResults)
{
    NS_LOG_FUNCTION(this << rnti << (uint16_t)measResults.measId);

    if (std::find(m_measIds.begin(), m_measIds.end(), measResults.measId) == m_measIds.end())
    {
        NS_LOG_WARN("Ignoring measId " << (uint16_t)measResults.measId);
        return;
    }

    // Each report lists all the cells for which A3 currently holds
    auto& state = m_ueStates[rnti];
    state.a3Triggered.clear();
    if (measResults.haveMeasResultNeighCells)
    {
        for (const auto& neighbour : measResults.measResultListEutra)
        {
            if (neighbour.haveRsrpResult)
            {
                state.a3Triggered[neighbour.physCellId] = {neighbour.rsrpResult, Simulator::Now()};
            }
        }
    }

    // Decide right away rather than at the next periodic evaluation
    EvaluateUe(rnti);
}

void
NrLocationHandoverAlgorithm::PeriodicEvaluation()
{
    NS_LOG_FUNCTION(this);

    auto gnb = GetServingGnb();
    if (gnb)
    {
        // Forget the UEs that left
        auto ueMap = gnb->GetRrc()->GetUeMap();
        for (auto it = m_ueStates.begin(); it != m_ueStates.end();)
        {
            it = ueMap.count(it->first) ? std::next(it) : m_ueStates.erase(it);
        }

        for (const auto& [rnti, ueManager] : ueMap)
        {
            EvaluateUe(rnti);
        }
    }

    m_evaluationEvent = Simulator::Schedule(m_evaluationPeriod,
                                            &NrLocationHandoverAlgorithm::PeriodicEvaluation,
                                            this);
}

void
NrLocationHandoverAlgorithm::EvaluateUe(uint16_t rnti)
{
    NS_LOG_FUNCTION(this << rnti);

    auto gnb = GetServingGnb();
    if (!gnb || !gnb->GetRrc()->HasUeManager(rnti))
    {
        return;
    }
    auto ueManager = gnb->GetRrc()->GetUeManager(rnti);
    auto& state = m_ueStates[rnti];
    if (state.imsi != ueManager->GetImsi())
    {
        // A new UE behind a reused RNTI: nothing of the old one applies
        state = UeState{};
        state.imsi = ueManager->GetImsi();
    }
    if (ueManager->GetState() != NrUeManager::CONNECTED_NORMALLY)
    {
        // Not ready for a handover (e.g. already in one): start over once it is
        state.d1Since.clear();
        return;
    }

    auto ue = GetUeDevice(state.imsi);
    if (!ue)
    {
        return;
    }
    auto ueMobility = ue->GetNode()->GetObject<MobilityModel>();
    const Vector uePosition = GetGeocentricPosition(ueMobility);

    // Ml1: with no reference location the serving beam does not cover the UE at all
    const auto servingReference = GetReferenceLocation(gnb, m_referenceLocation);
    const double ml1 = servingReference ? CalculateDistance(uePosition, *servingReference)
                                        : std::numeric_limits<double>::infinity();
    const bool servingConditionMet = ml1 - m_hysteresisLocation > m_thresh1;

    const Time now = Simulator::Now();
    uint16_t bestCellId = 0;
    double bestScore = -std::numeric_limits<double>::infinity();

    for (const auto& candidate : GetCandidateGnbs())
    {
        const uint16_t cellId = candidate->GetCellId();
        auto candidateMobility = candidate->GetNode()->GetObject<MobilityModel>();
        const auto reference = GetReferenceLocation(candidate, m_referenceLocation);
        const double ml2 = reference ? CalculateDistance(uePosition, *reference)
                                     : std::numeric_limits<double>::infinity();

        const bool d1Met = servingConditionMet && ml2 + m_hysteresisLocation < m_thresh2 &&
                           !m_occlusion->IsOccluded(ueMobility, candidateMobility);
        if (!d1Met)
        {
            state.d1Since.erase(cellId);
            continue;
        }
        const Time since = state.d1Since.emplace(cellId, now).first->second;
        if (now - since < m_timeToTrigger)
        {
            continue;
        }

        double score = -ml2;
        if (m_mode == LOCATION_AND_RSRP)
        {
            auto a3 = state.a3Triggered.find(cellId);
            if (a3 == state.a3Triggered.end() || now - a3->second.time > A3_REPORT_VALIDITY)
            {
                continue;
            }
            score = a3->second.rsrpRange;
        }

        NS_LOG_LOGIC("UE " << state.imsi << " cell " << cellId << " eligible: Ml1 " << ml1
                           << " Ml2 " << ml2 << " score " << score);
        if (score > bestScore)
        {
            bestScore = score;
            bestCellId = cellId;
        }
    }

    if (bestCellId != 0)
    {
        NS_LOG_INFO("Triggering handover of UE " << state.imsi << " (RNTI " << rnti
                                                 << ") from cell " << gnb->GetCellId()
                                                 << " to cell " << bestCellId);
        state.d1Since.clear();
        state.a3Triggered.clear();
        m_handoverManagementSapUser->TriggerHandover(rnti, bestCellId);
    }
}

std::optional<Vector>
NrLocationHandoverAlgorithm::GetReferenceLocation(Ptr<NrGnbNetDevice> gnb,
                                                  ReferenceLocationType type)
{
    auto mobility = gnb->GetNode()->GetObject<MobilityModel>();
    auto geo = DynamicCast<GeocentricMobilityModel>(mobility);
    if (!geo)
    {
        // A terrestrial cell: its center is the site itself
        return mobility->GetPosition();
    }

    const double earthRadius = geo->GetEarthSpheroidType() == GeographicPositions::SPHERE
                                   ? GeographicPositions::EARTH_SPHERE_RADIUS
                                   : GeographicPositions::EARTH_SEMIMAJOR_AXIS *
                                         (1.0 - GeographicPositions::EARTH_WGS84_FLATTENING);
    const Vector p = geo->GetPosition(PositionType::GEOCENTRIC);
    const double pLength = p.GetLength();
    const Vector nadir(p.x * earthRadius / pLength,
                       p.y * earthRadius / pLength,
                       p.z * earthRadius / pLength);

    if (type == NADIR)
    {
        return nadir;
    }

    auto scenario = Scenario::GetInstance();
    auto boresight = scenario ? scenario->GetGnbBoresight(gnb) : std::nullopt;
    if (!boresight)
    {
        // No directivity configured: the antenna keeps its default orientation, which carries
        // no meaning on a satellite, so assume the beam is nadir pointing
        NS_LOG_LOGIC("No boresight known for cell " << gnb->GetCellId() << ", using its nadir");
        return nadir;
    }

    // First intersection of the ray p + t * d (t > 0) with the Earth sphere
    const Vector d = *boresight;
    const double pd = p * d;
    const double discriminant = pd * pd - (pLength * pLength - earthRadius * earthRadius);
    if (discriminant < 0.0)
    {
        return std::nullopt;
    }
    const double t = -pd - std::sqrt(discriminant);
    if (t <= 0.0)
    {
        return std::nullopt;
    }
    return Vector(p.x + t * d.x, p.y + t * d.y, p.z + t * d.z);
}

Ptr<NrGnbNetDevice>
NrLocationHandoverAlgorithm::GetServingGnb()
{
    if (m_servingGnb)
    {
        return m_servingGnb;
    }
    for (auto node = NodeList::Begin(); node != NodeList::End(); ++node)
    {
        for (uint32_t i = 0; i < (*node)->GetNDevices(); ++i)
        {
            auto gnb = DynamicCast<NrGnbNetDevice>((*node)->GetDevice(i));
            if (!gnb)
            {
                continue;
            }
            PointerValue algorithm;
            gnb->GetAttribute("NrHandoverAlgorithm", algorithm);
            if (algorithm.Get<NrHandoverAlgorithm>() == this)
            {
                m_servingGnb = gnb;
                return m_servingGnb;
            }
        }
    }
    NS_LOG_WARN("No gNB device uses this handover algorithm");
    return nullptr;
}

const std::vector<Ptr<NrGnbNetDevice>>&
NrLocationHandoverAlgorithm::GetCandidateGnbs()
{
    if (m_candidatesKnown)
    {
        return m_candidateGnbs;
    }
    auto serving = GetServingGnb();
    auto scenario = Scenario::GetInstance();
    auto netId = scenario && serving ? scenario->GetNetId(serving) : std::nullopt;

    m_candidateGnbs.clear();
    std::vector<Ptr<NetDevice>> devices;
    if (netId)
    {
        devices = scenario->GetNrGnbDevices(*netId);
    }
    else
    {
        for (auto node = NodeList::Begin(); node != NodeList::End(); ++node)
        {
            for (uint32_t i = 0; i < (*node)->GetNDevices(); ++i)
            {
                devices.push_back((*node)->GetDevice(i));
            }
        }
    }
    for (const auto& device : devices)
    {
        auto gnb = DynamicCast<NrGnbNetDevice>(device);
        if (gnb && gnb != serving)
        {
            m_candidateGnbs.push_back(gnb);
        }
    }
    // The gNBs are all created before the simulation starts
    m_candidatesKnown = serving != nullptr;
    return m_candidateGnbs;
}

Ptr<NrUeNetDevice>
NrLocationHandoverAlgorithm::GetUeDevice(uint64_t imsi)
{
    if (auto it = m_ueByImsi.find(imsi); it != m_ueByImsi.end())
    {
        return it->second;
    }
    for (auto node = NodeList::Begin(); node != NodeList::End(); ++node)
    {
        for (uint32_t i = 0; i < (*node)->GetNDevices(); ++i)
        {
            if (auto ue = DynamicCast<NrUeNetDevice>((*node)->GetDevice(i)))
            {
                m_ueByImsi[ue->GetImsi()] = ue;
            }
        }
    }
    auto it = m_ueByImsi.find(imsi);
    return it != m_ueByImsi.end() ? it->second : nullptr;
}

} // namespace ns3
