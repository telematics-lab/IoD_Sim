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

#ifndef NR_LOCATION_HANDOVER_ALGORITHM_H
#define NR_LOCATION_HANDOVER_ALGORITHM_H

#include "earth-occlusion-spectrum-filter.h"

#include <ns3/event-id.h>
#include <ns3/net-device.h>
#include <ns3/nr-gnb-net-device.h>
#include <ns3/nr-handover-algorithm.h>
#include <ns3/nr-handover-management-sap.h>
#include <ns3/nr-rrc-sap.h>
#include <ns3/nr-ue-net-device.h>
#include <ns3/nstime.h>
#include <ns3/vector.h>

#include <map>
#include <optional>
#include <vector>

namespace ns3
{

/**
 * @ingroup handover
 * @brief Location based handover (3GPP Rel-17 event D1), optionally combined with event A3.
 *
 * Each cell has a reference location: the point where the boresight of its antenna meets the
 * Earth surface (the beam center), or the sub-satellite point of its node. The handover
 * towards a candidate cell is triggered when the condition of event D1 (TS 38.331 5.5.4.15a,
 * used as condEventD1 by the conditional handover of TS 38.331 5.3.5.13) holds for the whole
 * TimeToTrigger:
 *
 *   Ml1 - Hys > Thresh1  AND  Ml2 + Hys < Thresh2
 *
 * with Ml1 the distance of the UE from the reference location of the serving cell, Ml2 its
 * distance from the reference location of the candidate cell, Hys the HysteresisLocation.
 *
 * In mode "location+rsrp" the candidate must also be reported by the UE in an event A3
 * measurement report (RSRP based, with A3Hysteresis and A3TimeToTrigger, evaluated by the UE
 * as for NrA3RsrpHandoverAlgorithm), as in a conditional handover whose execution condition
 * pairs a location trigger with a radio one. Among the eligible candidates, the one with the
 * strongest reported RSRP is chosen; in mode "location" the one with the closest reference
 * location.
 *
 * 5G-LENA implements neither event D1 nor the conditional handover, so the D1 condition is
 * evaluated here, at the serving gNB, every EvaluationPeriod, from the true UE position (as a
 * UE with an exact GNSS fix reporting it at that period would let it do), and the handover is
 * executed as a regular network-triggered X2 handover, without preparing the target cells in
 * advance. Only gNBs of the same network that are in line of sight of the UE (see
 * EarthOcclusionSpectrumFilter) are candidates. The gNBs must be connected through X2.
 */
class NrLocationHandoverAlgorithm : public NrHandoverAlgorithm
{
  public:
    /// Which conditions trigger the handover
    enum Mode
    {
        LOCATION,          //!< Event D1 only
        LOCATION_AND_RSRP, //!< Event D1 and event A3 on the same candidate
    };

    /// How the reference location of a cell is derived
    enum ReferenceLocationType
    {
        BEAM_CENTER, //!< Intersection of the antenna boresight with the Earth surface
        NADIR,       //!< Point of the Earth surface below the gNB
    };

    NrLocationHandoverAlgorithm();
    ~NrLocationHandoverAlgorithm() override;

    static TypeId GetTypeId();

    void SetNrHandoverManagementSapUser(NrHandoverManagementSapUser* s) override;
    NrHandoverManagementSapProvider* GetNrHandoverManagementSapProvider() override;

    /**
     * @param gnb a gNB device
     * @param type how to derive the reference location
     * @return the reference location of the cell, in geocentric coordinates for a geocentric
     *         node (its position for any other node), or nothing if its beam misses the Earth
     */
    static std::optional<Vector> GetReferenceLocation(Ptr<NrGnbNetDevice> gnb,
                                                      ReferenceLocationType type);

  protected:
    void DoInitialize() override;
    void DoDispose() override;
    void DoReportUeMeas(uint16_t rnti, NrRrcSap::MeasResults measResults) override;

  private:
    /// Event A3 report of a neighbour cell
    struct A3Report
    {
        uint8_t rsrpRange; //!< Reported RSRP, in TS 36.133 range units
        Time time;         //!< When it was reported
    };

    /// Handover state of a UE served by this gNB
    struct UeState
    {
        uint64_t imsi{0};                         //!< Identifies the UE behind the RNTI
        std::map<uint16_t, Time> d1Since;         //!< Since when D1 holds, per cell
        std::map<uint16_t, A3Report> a3Triggered; //!< Cells in the last A3 reports
    };

    /// Evaluate the handover conditions of all the UEs of this gNB, then reschedule itself
    void PeriodicEvaluation();

    /**
     * Evaluate the handover conditions of a UE and trigger the handover when they hold
     *
     * @param rnti the RNTI of the UE
     */
    void EvaluateUe(uint16_t rnti);

    /// @return the gNB device this algorithm belongs to, found and cached on first use
    Ptr<NrGnbNetDevice> GetServingGnb();

    /// @return the gNB devices of the same network, other than the serving one
    const std::vector<Ptr<NrGnbNetDevice>>& GetCandidateGnbs();

    /**
     * @param imsi the IMSI of a UE
     * @return its device, or nullptr if there is none
     */
    Ptr<NrUeNetDevice> GetUeDevice(uint64_t imsi);

    /// SAP provider forwarding the measurement reports to this algorithm
    class Provider : public NrHandoverManagementSapProvider
    {
      public:
        Provider(NrLocationHandoverAlgorithm* algorithm);
        void ReportUeMeas(uint16_t rnti, NrRrcSap::MeasResults measResults) override;

      private:
        NrLocationHandoverAlgorithm* m_algorithm;
    };

    NrHandoverManagementSapUser* m_handoverManagementSapUser;
    Provider* m_handoverManagementSapProvider;

    Mode m_mode;
    ReferenceLocationType m_referenceLocation;
    double m_thresh1;            //!< Thresh1, on the distance from the serving reference [m]
    double m_thresh2;            //!< Thresh2, on the distance from the candidate reference [m]
    double m_hysteresisLocation; //!< Hys of event D1 [m]
    Time m_timeToTrigger;        //!< Time to trigger of event D1
    Time m_evaluationPeriod;     //!< How often event D1 is evaluated
    double m_a3HysteresisDb;     //!< Hysteresis (or offset, if negative) of event A3 [dB]
    Time m_a3TimeToTrigger;      //!< Time to trigger of event A3

    std::vector<uint8_t> m_measIds; //!< Measurement ids of the A3 reports
    std::map<uint16_t, UeState> m_ueStates;
    EventId m_evaluationEvent;
    Ptr<EarthOcclusionSpectrumFilter> m_occlusion;

    Ptr<NrGnbNetDevice> m_servingGnb;
    std::vector<Ptr<NrGnbNetDevice>> m_candidateGnbs;
    bool m_candidatesKnown{false};
    std::map<uint64_t, Ptr<NrUeNetDevice>> m_ueByImsi;
};

} // namespace ns3

#endif // NR_LOCATION_HANDOVER_ALGORITHM_H
