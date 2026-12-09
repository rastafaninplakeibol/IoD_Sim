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

#include "ue-threshold-tuner.h"

#include <ns3/log.h>
#include <ns3/random-variable-stream.h>
#include <ns3/simulator.h>

#ifdef ENABLE_LSTM_BACKEND
#include <httplib.h>
#endif

#include <iomanip>
#include <sstream>

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("UeThresholdTuner");

UeThresholdTuner&
UeThresholdTuner::Get()
{
    static UeThresholdTuner instance;
    return instance;
}

void
UeThresholdTuner::Reset()
{
    m_ues.clear();
    m_random = nullptr;
}

void
UeThresholdTuner::Track(uint64_t imsi, const std::string& backendUrl, Time queryPeriod)
{
    if (m_ues.count(imsi))
    {
        return;
    }
    if (m_ues.empty())
    {
        m_backendUrl = backendUrl;
        m_queryPeriod = queryPeriod;
    }
    m_ues[imsi] = UeData{};
    NS_LOG_INFO("Tuning the thresholds of UE " << imsi << " through " << m_backendUrl);
    Simulator::Schedule(Seconds(SamplePeriodS), &UeThresholdTuner::Sample, this, imsi);
}

bool
UeThresholdTuner::IsTracked(uint64_t imsi) const
{
    return m_ues.count(imsi) != 0;
}

UeThresholdTuner::Thresholds
UeThresholdTuner::GetThresholds(uint64_t imsi) const
{
    auto it = m_ues.find(imsi);
    return it != m_ues.end() ? it->second.thresholds : Thresholds{};
}

std::vector<double>
UeThresholdTuner::SampleFeatures(uint64_t imsi)
{
    // PLACEHOLDER: this is where the real features of the UE go (serving and target RSRP, SINR,
    // distances from the beam centers, slopes, the four strongest candidates...), computed from
    // what the UE and the satellites look like at this instant.
    if (!m_random)
    {
        m_random = CreateObject<UniformRandomVariable>();
    }
    std::vector<double> features(FeatureCount);
    for (auto& f : features)
    {
        f = m_random->GetValue(-1.0, 1.0);
    }
    return features;
}

void
UeThresholdTuner::Sample(uint64_t imsi)
{
    auto it = m_ues.find(imsi);
    if (it == m_ues.end())
    {
        return;
    }
    auto& ue = it->second;

    // "imsi,f1,...,f24,simTime": the sim time only timestamps the backend's log
    std::ostringstream line;
    line << imsi;
    for (double f : SampleFeatures(imsi))
    {
        line << "," << std::fixed << std::setprecision(6) << f;
    }
    line << "," << std::fixed << std::setprecision(6) << Simulator::Now().GetSeconds() << "\n";
    ue.window.push_back(line.str());
    if (ue.window.size() > WindowVectors)
    {
        ue.window.pop_front();
    }

    if (++ue.samplesSinceQuery >= m_queryPeriod.GetSeconds() / SamplePeriodS)
    {
        ue.samplesSinceQuery = 0;
        Query(imsi, ue);
    }
    Simulator::Schedule(Seconds(SamplePeriodS), &UeThresholdTuner::Sample, this, imsi);
}

void
UeThresholdTuner::Query(uint64_t imsi, UeData& ue)
{
#ifdef ENABLE_LSTM_BACKEND
    std::string body;
    for (const auto& line : ue.window)
    {
        body += line;
    }

    httplib::Client client(m_backendUrl);
    client.set_max_timeout(3000);
    auto res = client.Post("/optimizer/per_ue", body, "text/plain");
    if (!res || res->status != 200)
    {
        if (!ue.failureReported)
        {
            ue.failureReported = true;
            NS_LOG_UNCOND("UeThresholdTuner: no answer from "
                          << m_backendUrl << " for UE " << imsi << " ("
                          << (res ? std::to_string(res->status) : "unreachable")
                          << "), keeping its thresholds");
        }
        return;
    }
    ue.failureReported = false;

    if (res->body == "NA")
    {
        return;
    }
    std::istringstream answer(res->body);
    Thresholds t;
    if (!(answer >> t.serving >> t.approach))
    {
        NS_LOG_WARN("Unparsable answer for UE " << imsi << ": " << res->body);
        return;
    }
    ue.thresholds = t;
    NS_LOG_INFO("UE " << imsi << " thresholds: serving x" << t.serving << ", approach x"
                      << t.approach);
#else
    NS_LOG_LOGIC("Backend support not built: UE " << imsi << " keeps its thresholds");
#endif
}

} // namespace ns3
