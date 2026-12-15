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

#include "nr-same-role-spectrum-filter.h"

#include "ns3/boolean.h"
#include "ns3/log.h"
#include "ns3/net-device.h"
#include "ns3/nr-gnb-net-device.h"
#include "ns3/nr-ue-net-device.h"
#include "ns3/spectrum-phy.h"
#include "ns3/spectrum-signal-parameters.h"

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("NrSameRoleSpectrumFilter");

NS_OBJECT_ENSURE_REGISTERED(NrSameRoleSpectrumFilter);

namespace
{

/// Role of the NR device a SpectrumPhy belongs to
enum class NrRole
{
    OTHER,
    UE,
    GNB
};

NrRole
GetNrRole(Ptr<const SpectrumPhy> phy)
{
    // dynamic_cast on the raw pointer, instead of DynamicCast, to avoid creating two more Ptr
    // on this hot path
    Ptr<NetDevice> device = phy->GetDevice();
    const NetDevice* dev = PeekPointer(device);
    if (dynamic_cast<const NrUeNetDevice*>(dev))
    {
        return NrRole::UE;
    }
    if (dynamic_cast<const NrGnbNetDevice*>(dev))
    {
        return NrRole::GNB;
    }
    return NrRole::OTHER;
}

} // namespace

TypeId
NrSameRoleSpectrumFilter::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::NrSameRoleSpectrumFilter")
            .SetParent<SpectrumTransmitFilter>()
            .SetGroupName("IoDSim")
            .AddConstructor<NrSameRoleSpectrumFilter>()
            .AddAttribute("Enabled",
                          "Drop NR transmissions from a UE to another UE and from a gNB to "
                          "another gNB. Safe with FDD or with the same fixed DL/UL pattern in "
                          "every cell; with flexible slots it removes cross-link interference.",
                          BooleanValue(false),
                          MakeBooleanAccessor(&NrSameRoleSpectrumFilter::m_enabled),
                          MakeBooleanChecker());
    return tid;
}

void
NrSameRoleSpectrumFilter::Install(Ptr<SpectrumChannel> channel)
{
    auto filter = CreateObject<NrSameRoleSpectrumFilter>();
    if (!filter->m_enabled)
    {
        return;
    }
    for (Ptr<const SpectrumTransmitFilter> p = channel->GetSpectrumTransmitFilter(); p;
         p = p->GetNext())
    {
        if (DynamicCast<const NrSameRoleSpectrumFilter>(p))
        {
            return;
        }
    }
    channel->AddSpectrumTransmitFilter(filter);
}

bool
NrSameRoleSpectrumFilter::DoFilter(Ptr<const SpectrumSignalParameters> params,
                                   Ptr<const SpectrumPhy> receiverPhy)
{
    if (!m_enabled || !params->txPhy)
    {
        return false;
    }
    const NrRole txRole = GetNrRole(params->txPhy);
    if (txRole == NrRole::OTHER)
    {
        return false;
    }
    return txRole == GetNrRole(receiverPhy);
}

int64_t
NrSameRoleSpectrumFilter::DoAssignStreams(int64_t stream)
{
    return 0;
}

} // namespace ns3
