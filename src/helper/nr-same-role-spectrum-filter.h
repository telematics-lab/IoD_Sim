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

#ifndef NR_SAME_ROLE_SPECTRUM_FILTER_H
#define NR_SAME_ROLE_SPECTRUM_FILTER_H

#include "ns3/spectrum-channel.h"
#include "ns3/spectrum-transmit-filter.h"

namespace ns3
{

/**
 * Drops NR transmissions from a UE towards another UE, and from a gNB towards another gNB,
 * before the channel copies the signal, schedules its reception and runs the (expensive)
 * propagation and fast fading models on it.
 *
 * Such signals are never decoded: they only matter as cross-link interference, which only
 * exists when neighbouring cells use different transmission directions at the same time, i.e.
 * with flexible (F) slots or misaligned TDD patterns. With FDD, or with the same fixed DL/UL
 * pattern in every cell, dropping them does not change the results. Otherwise it removes the
 * UE-to-UE and gNB-to-gNB interference, so the filter is disabled by default.
 *
 * Any pair where either end is not an NR UE or gNB device is always let through.
 */
class NrSameRoleSpectrumFilter : public SpectrumTransmitFilter
{
  public:
    static TypeId GetTypeId();

    /**
     * Add an NrSameRoleSpectrumFilter to the channel if the filter is enabled (see the Enabled
     * attribute) and the channel does not already have one.
     *
     * @param channel the spectrum channel to be filtered
     */
    static void Install(Ptr<SpectrumChannel> channel);

  private:
    bool DoFilter(Ptr<const SpectrumSignalParameters> params,
                  Ptr<const SpectrumPhy> receiverPhy) override;
    int64_t DoAssignStreams(int64_t stream) override;

    bool m_enabled; //!< Whether the filter drops anything at all
};

} // namespace ns3

#endif /* NR_SAME_ROLE_SPECTRUM_FILTER_H */
