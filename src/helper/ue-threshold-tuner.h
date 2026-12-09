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

#ifndef UE_THRESHOLD_TUNER_H
#define UE_THRESHOLD_TUNER_H

#include <ns3/nstime.h>
#include <ns3/ptr.h>

#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace ns3
{

class UniformRandomVariable;

/**
 * @ingroup handover
 * @brief Holds, per UE, the multipliers applied to the thresholds of the location handover, and
 *        keeps them up to date by asking a backend (e.g. an LSTM server).
 *
 * PLACEHOLDER. It shows the message passing and nothing more:
 *  - every SamplePeriod (10 ms) a feature vector is collected for each tracked UE, through
 *    SampleFeatures(), and the newest WindowVectors are kept;
 *  - every QueryPeriod (1 s) the whole window is POSTed to <BackendUrl>/optimizer/per_ue, one
 *    "imsi,f1,...,f24,simTime" line per vector, oldest first;
 *  - the answer "cS cT" becomes the thresholds of that UE; "NA" (backend window not full)
 *    leaves them untouched.
 *
 * What is fake is the content of the vector (SampleFeatures() draws random numbers): replace
 * that one function with the real computation, the rest already speaks the wire protocol of the
 * LSTM backend (python_agent_server/server.py of the NTN handover study).
 *
 * The multipliers scale the thresholds configured on the handover algorithm: a UE nobody
 * answered for keeps 1:1, i.e. the plain configured thresholds.
 */
class UeThresholdTuner
{
  public:
    /// Multipliers of the two location thresholds of a UE
    struct Thresholds
    {
        double serving{1.0};  //!< on DistanceThreshFromReference1 (leaving the serving cell)
        double approach{1.0}; //!< on DistanceThreshFromReference2 (approaching the candidate)
    };

    static constexpr size_t FeatureCount = 24;   //!< features per vector
    static constexpr size_t WindowVectors = 200; //!< vectors per request

    static UeThresholdTuner& Get();

    /**
     * Start tuning a UE (no effect if it already is). The first call of a run also sets the
     * backend and the period for all the UEs.
     *
     * @param imsi the UE
     * @param backendUrl base URL of the backend
     * @param queryPeriod how often the backend is asked
     */
    void Track(uint64_t imsi, const std::string& backendUrl, Time queryPeriod);

    /// @return whether the UE is already being tuned
    bool IsTracked(uint64_t imsi) const;

    /// @return the multipliers of a UE, 1:1 if it is not tracked or not answered yet
    Thresholds GetThresholds(uint64_t imsi) const;

    /// Forget everything (a new simulation in the same process)
    void Reset();

  private:
    UeThresholdTuner() = default;

    struct UeData
    {
        Thresholds thresholds;
        std::deque<std::string> window; //!< newest WindowVectors lines
        uint32_t samplesSinceQuery{0};
        bool failureReported{false};
    };

    /// PLACEHOLDER: the feature vector of a UE right now (random for the time being)
    std::vector<double> SampleFeatures(uint64_t imsi);

    /// Collect a vector of a UE, ask the backend when due, then reschedule itself
    void Sample(uint64_t imsi);

    /// POST the window of a UE and store the thresholds answered
    void Query(uint64_t imsi, UeData& ue);

    static constexpr double SamplePeriodS = 0.01; //!< the training grid of the LSTM

    std::string m_backendUrl;
    Time m_queryPeriod{Seconds(1)};
    std::map<uint64_t, UeData> m_ues;
    Ptr<UniformRandomVariable> m_random;
};

} // namespace ns3

#endif // UE_THRESHOLD_TUNER_H
