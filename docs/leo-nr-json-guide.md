# LEO-NR Communication Scenario Guide

This document describes all configurable options in simulations using the leo and nr modules in IoD-Sim.

## Index
1. [Global Configuration](#global-configuration)
  - [`logOnFile`](#logonfile), [`pcapLog`](#pcaplog) and [`logComponents`](#logcomponents)
2. [World Configuration](#world-configuration)
3. [NR Configuration](#nr-configuration)
  - [NR Band Configurations](#nr-band-configurations)
  - [NR MAC and Network Layer](#nr-mac-and-network-layer)
  - [UE and gNB Configuration in IoD-Sim with NR](#ue-and-gnb-configuration-in-iod-sim-with-nr)
4. [Vehicles on Earth](#vehicles-on-earth)
5. [LEO Satellites](#leo-satellites)
6. [Configuration Examples](#configuration-examples)
7. [NR Radio Environment Map](#nr-radio-environment-map)

---

## Global Configuration

### `resultsPath` or `resultPath`
**Type:** `string`
**Description:** Path where simulation results and logs will be saved. You must specify exactly one of these two options:
- `resultsPath`: Saves results in a dynamically generated subfolder inside the specified path, formatted as `<scenario_name>-<date>-<time>`.
- `resultPath`: Saves results *exactly* in the specified directory, without generating a subfolder.

**Example:**
```json
{
  "resultsPath": "../results/"
}
```

### `logOnFile`
**Type:** `boolean` — **Default:** `true`

**Description:** Enables the textual and structured output of a run: the XML report, the
NR/LTE statistic traces (`Nr*MacStats.txt`, `Nr*RlcStats.txt`, `RxPacketTrace.txt`, ...), the
IPv4 routing table dump, and the redirection of `NS_LOG` output into `scenario.log`. These are
the files the scripts in `analysis/` read, and they are small, so it is on by default.

Note that it also redirects `std::clog`: with `logOnFile` enabled `NS_LOG` output goes to
`<resultPath>/scenario.log`, and with it disabled it goes to standard output. It never goes to
standard error. Disabling it also disables `NrHelper::EnableTraces()`, so a run without it
produces no NR statistic file at all.

**Example:**
```json
{
  "logOnFile": true
}
```

### `pcapLog`
**Type:** `boolean` — **Default:** `false`

**Description:** Enables per-packet captures: the `.pcap` files and the equivalent ASCII `.tr`
dumps of the internet backbone CSMA links, the WiFi PHY captures, and the LTE S1-U/X2 link
captures.

It deliberately does *not* cover the NR EPC captures, which stay behind the separate
per-layer `phyLayer[].enablePcap` key: those open one file per S1-U and X2 link, and on a
`fullMeshX2Links` topology that means hundreds of simultaneously open files, which aborts the
run. Enable that one only on small topologies.

These files are orders of magnitude larger than everything else a run produces: on the 50-UE
`leo-nr-congestion-50users` scenario they amount to roughly 3.9 GB out of the ~4.5 GB a run
writes, so turning them off removes about 82% of the output. The saving is in disk space and
I/O rather than CPU — these scenarios are simulation-bound, so do not expect a large speedup —
which is why they are opt-in and fully independent from `logOnFile`.

Enable it when you need the pcap-based scripts in `analysis/` (`pcap-get_pdr.py`,
`pcap-throughput_per_drone.py`, `pcap-get_udp.sh`, ...); leave it off otherwise.

**Example:**
```json
{
  "pcapLog": true
}
```

### `logComponents`
**Type:** `array[string]` — **Default:** `[]`

**Description:** ns-3 log components to enable, at `LOG_ALL`, for the run. Their output goes
wherever `logOnFile` sends it (`scenario.log` or standard output).

Be careful with per-packet components — `NrSpectrumPhy`, `NrEesmErrorModel`,
`ThreeGppSpectrumPropagationLossModel`, `UdpL4Protocol`, `PacketSink`, `NrPdcp` — as they log
once per transmission and dominate everything else a run produces. On the 30 s single-UE
`leo-nr-isl-link` scenario, a list containing those three produced a **3.5 GB** `scenario.log`;
reducing the list to `["Scenario"]` brought it to **4 KB**, and the whole run output from
3.5 GB to 3.2 MB.

`Scenario` alone is IoD_Sim's own high-level narrative (configuration steps, entity setup) and
costs nothing, so it is a good default to keep. Enable the per-packet components only for a
targeted debugging run, on a short duration.

**Example:**
```json
{
  "logComponents": ["Scenario"]
}
```

### `internetBackbone`
**Type:** `object`
**Description:** Configuration of the simulated internet backbone that connects remotes and network gateways.

| Parameter | Type | Description | Default |
|-----------|------|-------------|---------|
| `dataRate` | string | The DataRate of the CSMA link used for the backbone. | `"100Gbps"` |
| `delay` | string | The delay of the CSMA link used for the backbone. | `"0ms"` |
| `ipv4Base` | string | The base IPv4 address for the backbone network. | `"200.0.0.0"` |
| `ipv4Mask` | string | The network mask for the backbone IPv4 network. | `"255.0.0.0"` |

**Example:**
```json
"internetBackbone": {
  "dataRate": "100Gbps",
  "delay": "0ms",
  "ipv4Base": "200.0.0.0",
  "ipv4Mask": "255.0.0.0"
}
```

### `staticNs3Config`
**Type:** `array[object]`
**Description:** Array of static ns-3 configurations to apply before the simulation. Each object has `name` (attribute name) and `value`.

It is advisable to set some global parameters useful for configuring certain nr settings and configurations on the earth model used in LEO and NTN propagation models.

For Nr, in the lena examples, the default value of the RLC UM buffer is "overridden" to avoid packet loss in high-latency scenarios such as satellite ones.
```json
{
  "name": "ns3::NrRlcUm::MaxTxBufferSize",
  "value": 999999999
}
```

While for LEO configurations, it is important to specify the type of earth spheroid used in the geocentric mobility model and in the NTN propagation models. Usually, it is convenient to use a perfect sphere (`SPHERE`) for the positioning of satellites and ground vehicles.
```json
{
  "name": "ns3::GeocentricMobilityModel::EarthSpheroidType",
  "value": "SPHERE"
}
```

Furthermore, we can specify the precision of the mobility models, setting the position update frequency for the various models (scheduling the updates in which CourseChange will be called).

```json
{
  "name": "ns3::GeoLeoOrbitMobility::Precision",
  "value": "1s"
},
{
  "name": "ns3::GeoConstantVelocityMobility::Precision",
  "value": "1s"
}
```

In this example, we set the frequency to 1 second in the LEO orbital mobility models and in the constant velocity mobility models used by ground vehicles.

For Multibeam Scenarios created by adding more gNB devices on the same node, for simulating different frequencies between beams on the same satellite, same-node interference can be disabled by setting the following parameter:

```json
{
  "name": "ns3::NrSpectrumPhy::SameNodeInterference",
  "value": false
}
```

#### Earth occlusion filter

Every NR channel drops a transmission towards a receiver when the straight line between the two crosses the Earth, before the channel runs the propagation, fast fading and interference models on it. Without it, each satellite gNB would reach every UE on the planet: the 3GPP NTN models clamp negative elevation angles to 10°, so a satellite on the other side of the Earth would be processed as if it were just above the horizon. Since only a few percent of a LEO constellation is visible from any point on the ground, the filter is what keeps the running time growing with the number of links in view rather than with the number of satellites times the number of UEs.

The filter only applies when both ends use a geocentric mobility model (LEO satellites and vehicles on Earth); links between nodes in local cartesian coordinates are never filtered. It is enabled by default and configured with:

| Attribute | Type | Default | Description |
|-----------|------|---------|-------------|
| `ns3::EarthOcclusionSpectrumFilter::Enabled` | bool | `true` | Drop transmissions whose line of sight crosses the Earth. Set to `false` to deliver every transmission to every receiver (much slower). |
| `ns3::EarthOcclusionSpectrumFilter::Margin` | double | `1000` | How deep (in meters) below the Earth surface the line of sight must pass for the link to be considered occluded. Keeps terminals slightly below the geometric horizon, and nearby ground nodes, connected. |

```json
{
  "name": "ns3::EarthOcclusionSpectrumFilter::Enabled",
  "value": true
},
{
  "name": "ns3::EarthOcclusionSpectrumFilter::Margin",
  "value": 1000.0
}
```

The same visibility check is applied to the candidates of every [`attachMethod`](#attachmethod).

#### Same-role filter

The same-role filter drops NR transmissions from a UE to another UE and from a gNB to another gNB. It is **disabled by default** because these signals do matter as cross-link interference whenever neighbouring cells transmit in different directions at the same time:

| Attribute | Type | Default | Description |
|-----------|------|---------|-------------|
| `ns3::NrSameRoleSpectrumFilter::Enabled` | bool | `false` | Drop NR transmissions from a UE to another UE and from a gNB to another gNB. |

```json
{
  "name": "ns3::NrSameRoleSpectrumFilter::Enabled",
  "value": true
}
```

## World Configuration

### `world.size`
**Description:** Dimensions of the simulated space in meters.

| Parameter | Type | Description |
|-----------|------|-------------|
| `X` | string | Dimension along the X axis |
| `Y` | string | Dimension along the Y axis |
| `Z` | string | Dimension along the Z axis (altitude) |

**Example:**
```json
"world": {
  "size": {
    "X": "40000000",
    "Y": "40000000",
    "Z": "40000000"
  }
}
```

In these models, it is necessary to set a very large world dimension because we will have the earth at the center of the coordinates and the satellites in LEO orbits around it, so we must consider a dimension that can encompass everything like the one provided in this example.

---

## NR Configuration

In the `phyLayer` settings, we can configure a physical layer of type `nr` which will be supported by 5g-lena and allows configuration with the following options:


### `type`
**Type:** `string`
**Options:** `nr`, `lte`, `wifi`, `none`
**Description:** Type of physical layer. In our case, it is `nr` for 5G NR (New Radio) communications.

### `attachMethod`
**Type:** `string`
**Options:** `closest`, `max-rsrp`, `sinr-distance-dynamic`, `none`
**Default:** `max-rsrp`
**Description:** Method used to attach UEs to gNBs.
- `closest`: Attaches the UE to the geographically closest gNB. When the [Earth occlusion filter](#earth-occlusion-filter) is enabled, only the gNBs in line of sight of the UE are considered. A UE with no gNB in line of sight logs a warning and keeps checking every 100 ms, attaching to the closest visible gNB as soon as one rises above its horizon.
- `max-rsrp`: Attaches the UE to the gNB with the strongest signal (RSRP). When the [Earth occlusion filter](#earth-occlusion-filter) is enabled, only the gNBs in line of sight of the UE at attach time are considered. A UE with no gNB in line of sight logs a warning and keeps checking every 100 ms, attaching to the strongest visible gNB as soon as one rises above its horizon.
- `sinr-distance-dynamic`: Dynamically attaches the UE in the background to the first gNB that satisfies the minimum SINR requirements for the distance, checking every second. It relies on the `DistanceSinrTable` parameter defined in the handover configuration. `NrSinrDistanceHandoverAlgorithm` should be used. When the [Earth occlusion filter](#earth-occlusion-filter) is enabled, only the gNBs in line of sight of the UE are considered, both as candidates and as interferers in the SINR estimate; a UE with none in sight stays unattached until a later check.
- `none`: Does not perform attachment.

### `advancedOptions`
**Optional**
**Type:** `object`
**Description:** Advanced configuration options for the NR PHY layer.

#### `advancedOptions.sinr-distance-attach`
**Description:** Configuration for the SINR-Distance based attachment logic. This mechanism allows UEs to attach to gNBs based on a combination of distance and minimum SINR requirements, useful for satellite scenarios where traditional attachment methods might not be sufficient.

**Parameters:**
- `precision` (string): Time interval for evaluating the attachment logic (e.g., "100ms").
- `threshold` (double): Hysteresis threshold in dB. A UE will only handover to a new gNB if the new gNB's SINR is better than the current gNB's SINR by at least this threshold. Default: `2.0`.
- `table` (array): A list of distance-SINR pairs defining the minimum required SINR for a given distance.

**Table Entry Parameters:**
- `maxDistance` (double): The maximum distance (in meters) for which this rule applies.
- `minSINR` (double): The minimum required SINR (in dB) for the corresponding distance.

**Logic:**
The simulation periodically evaluates the attachment for each UE. For each candidate gNB, it checks the distance. It finds the appropriate rule in the `table` (the entry with the smallest `maxDistance` that is greater than or equal to the actual distance). If the estimated SINR is above the `minSINR` for that rule, the gNB is considered a candidate. The UE attaches to the candidate with the best SINR. Hysteresis is applied using the `threshold` to prevent ping-pong effects during handovers.

**Example:**
```json
"advancedOptions": {
  "sinr-distance-attach": {
    "precision": "100ms",
    "threshold": 3.0,
    "table": [
      {
        "maxDistance": 50000,
        "minSINR": -30.0
      },
      {
        "maxDistance": 100000,
        "minSINR": -20.0
      },
      {
        "maxDistance": 500000,
        "minSINR": -10.0
      }
    ]
  }
}
```

#### `advancedOptions.islDelayMode`
**Description:** Configuration for the Inter-Satellite Link (ISL) routing delay module. This mode dynamcally adjusts the latency of the `PointToPoint` S1-U link between LEO-sat gNBs and the core network by modeling minimum-delay ISL hop topology. Satellites route backwards through an ISL mesh to reach the nearest connected ground station.

**Parameters:**
- `precision` (string): Time interval for recalculating distances, graph topology, and updating delays (e.g., "100ms"). Default: `100ms`.
- `additionalDelay` (string): A fixed additional delay added to the shortest path calculated propagation delay (e.g., "10ms"). Default: `0ms`.
- `maxISLSatDistance` (double): The maximum 3D distance in meters allowed between two satellites to form an ISL edge. Default: `3000000.0` (3000km).
- `maxGroundStationDistance` (double): The maximum 3D distance in meters allowed between a satellite and a ground station to form a direct downlink edge. Default: infinity.
- `groundStations` (array of arrays): A list of coordinate pairs `[latitude, longitude]` defining the locations of available ground stations.

**Logic:**
The simulation periodically (every `precision` interval) builds an undirected graph of all satellite gNBs. An ISL edge is populated between satellites if their distance is `<= maxISLSatDistance`. Satellites are additionally tethered to a Virtual Earth node if they lie within `maxGroundStationDistance` of any predefined ground station. The delay weight of the ISL/downlink edges is the propagation delay (distance over speed of light). Dijkstra's shortest-path algorithm is executed starting at the Virtual Earth node to find the lowest possible cumulative delay towards the core network for each satellite. The final shortest delay + `additionalDelay` is dynamically applied to the `PointToPointChannel` attributes. Unreachable satellites receive an effectively infinite delay of 1 hour to drop packets.

**Example:**
```json
"advancedOptions": {
  "islDelayMode": {
    "precision": "100ms",
    "additionalDelay": "5ms",
    "maxISLSatDistance": 3000000.0,
    "maxGroundStationDistance": 2000000.0,
    "groundStations": [
      [45.0, 9.0],
      [40.7128, -74.0060]
    ]
  }
}
```

### `fullMeshX2Links`
**Optional**
**Type:** `boolean`
**Default:** `true`
**Description:** If set to `true`, the simulation will automatically create X2 interfaces between all pairs of gNBs configured within this PHY layer, creating a full mesh topology. This enables X2 handovers between any pair of gNBs.

### `channels`
**Description:** Array of channels (Operation Bands) available for communication.

## NR Channel Configurations

We have the possibility to configure various NR channels with different scenarios, propagation models, and frequencies.

In particular, for the single channel, we have the following configurable parameters:

### `channels[i].scenario`
**Type**: `string`
**Options:** `InF`, `InH`, `UMa`, `UMi`, `RMa`, `InH-OfficeMixed`, `InH-OfficeOpen`, `V2V-Highway`, `V2V-Urban`, `NTN-DenseUrban`, `NTN-Urban`, `NTN-Suburban`, `NTN-Rural`
**Description:** Propagation scenario for the NR channel.

In the scenarios of our interest for LEO-satellite communications, it is convenient to use `NTN-*` scenarios such as `NTN-Suburban`, `NTN-Urban`, `NTN-DenseUrban`, or `NTN-Rural` depending on the type of terrestrial environment where the vehicles are located.

### `channels[i].propagationModel`
**Type:** `string`
**Options:** `NYU`, `TwoRay`, `ThreeGpp`
**Description:** Propagation model for the NR channel.

The choice of scenario, model conditions, and propagation model type will influence the calculation of path loss and channel quality between nodes, defining the ns3 ChannelModel according to a table.

In particular, with this parameter, we define the "Spectrum Propagation Loss Model" used to calculate the path loss between nodes.
| ChannelModel | SpectrumPropagationLossModel |
|---------------|------------------------------|
| ChannelModel::ThreeGpp | ThreeGppSpectrumPropagationLossModel |
| ChannelModel::TwoRay | TwoRaySpectrumPropagationLossModel |
| ChannelModel::NYU | NYUSpectrumPropagationLossModel |

### `channels[i].conditionModel`
**Type:** `string`
**Options:** `NLOS`, `LOS`, `Buildings`, `Default`
**Description:** Channel condition model for the NR channel.

With this option, we can specify a specific Channel Condition Model. If we select 'Default', this will be automatically chosen based on the selected scenario and propagation model.

#### Lookup Table: Available Propagation Models

The following table shows the valid combinations of **Propagation Model** and **Scenario**:

##### ThreeGpp and TwoRay Models

In case we set TwoRay as the propagation model, the same scheme as ThreeGpp will be used for the available scenarios.

The Channel Condition Model will be used if conditionModel is "Default".

| Scenario | Propagation Loss Model | Channel Condition Model (Default conditions) | Description |
|----------|------------------------|------------------------|-------------|
| `RMa` | ThreeGppRmaPropagationLossModel | ThreeGppRmaChannelConditionModel | Rural Macrocell |
| `UMa` | ThreeGppUmaPropagationLossModel | ThreeGppUmaChannelConditionModel | Urban Macrocell |
| `UMi` | ThreeGppUmiStreetCanyonPropagationLossModel | ThreeGppUmiStreetCanyonChannelConditionModel | Urban Microcell (Street Canyon) |
| `InH-OfficeOpen` | ThreeGppIndoorOfficePropagationLossModel | ThreeGppIndoorOpenOfficeChannelConditionModel | Indoor Office (Open) |
| `InH-OfficeMixed` | ThreeGppIndoorOfficePropagationLossModel | ThreeGppIndoorMixedOfficeChannelConditionModel | Indoor Office (Mixed) |
| `V2V-Highway` | ThreeGppV2vHighwayPropagationLossModel | ThreeGppV2vHighwayChannelConditionModel | Vehicle-to-Vehicle Highway |
| `V2V-Urban` | ThreeGppV2vUrbanPropagationLossModel | ThreeGppV2vUrbanChannelConditionModel | Vehicle-to-Vehicle Urban |
| `NTN-DenseUrban` | ThreeGppNTNDenseUrbanPropagationLossModel | ThreeGppNTNDenseUrbanChannelConditionModel | Non-Terrestrial Network (Dense Urban) |
| `NTN-Urban` | ThreeGppNTNUrbanPropagationLossModel | ThreeGppNTNUrbanChannelConditionModel | Non-Terrestrial Network (Urban) |
| `NTN-Suburban` | ThreeGppNTNSuburbanPropagationLossModel | ThreeGppNTNSuburbanChannelConditionModel | Non-Terrestrial Network (Suburban) |
| `NTN-Rural` | ThreeGppNTNRuralPropagationLossModel | ThreeGppNTNRuralChannelConditionModel | Non-Terrestrial Network (Rural) |

##### NYU Models

The Channel Condition Model will be used if conditionModel is "Default".

| Scenario | Propagation Loss Model | Channel Condition Model (Default conditions) | Description |
|----------|------------------------|------------------------|-------------|
| `RMa` | NYURmaPropagationLossModel | NYURmaChannelConditionModel | Rural Macrocell |
| `UMa` | NYUUmaPropagationLossModel | NYUUmaChannelConditionModel | Urban Macrocell |
| `UMi` | NYUUmiPropagationLossModel | NYUUmiChannelConditionModel | Urban Microcell |
| `InH` | NYUInHPropagationLossModel | NYUInHChannelConditionModel | Indoor |
| `InF` | NYUInFPropagationLossModel | NYUInFChannelConditionModel | In-Factory |


#### Channel Condition Model on conditionModel != "Default"

If conditionModel is set to a value other than "Default", the Channel Condition Model will be chosen based on the following table:

| Condition | Channel Condition Model |
|------------|-------------------------|
| NLOS       | NeverLosChannelConditionModel |
| LOS        | AlwaysLosChannelConditionModel |
| Buildings  | BuildingsChannelConditionModel |

### `channels[i].pathlossAttributes`
**Type:** `array`
**Description:** List of path loss attributes for the specified channel. Each path loss attribute is defined by an object specifying the attribute name and value.
**Notes:** These attributes are passed to the selected PropagationLoss model, so the available parameters depend on the chosen propagation model.

In general, for ThreeGpp (or TwoRay) models, we have these attributes taken from the generic ThreeGppPropagationLossModel:

| Name | Type | Initial Value | Description |
|------|------|----------------|-------------|
| `BuildingPenetrationLossesEnabled` | boolean | true | Enable/disable building penetration losses |
| `EnforceParameterRanges` | boolean | false | Whether to strictly enforce TR38.901 applicability ranges |
| `ShadowingEnabled` | boolean | true | Enable/disable shadowing effect |

While for NYU models, we have these attributes taken from the generic NYUPropagationLossModel:

| Name | Type | Initial Value | Description |
|------|------|----------------|-------------|
| `FoliageLoss` | double | 0.4 | Foliage loss in dB |
| `ShadowingEnabled` | boolean | true | Enable/disable shadowing effect |
| `O2ILosstype` | string | "Low Loss" | Outdoor-to-Indoor (O2I) penetration loss type - "Low Loss" or "High Loss" |
| `FoliageLossEnabled` | boolean | false | Enable/disable foliage loss |
| `AtmosphericLossEnabled` | boolean | false | Enable/disable atmospheric loss |
| `Pressure` | double | 1013.25 | Barometric pressure in mbar |
| `Humidity` | double | 50 | Humidity in percentage |
| `Temperature` | double | 20 | Temperature in degrees Celsius |
| `RainRate` | double | 0 | Rain rate in mm/hr |

For specific models, there might be additional more specific attributes available, for which reference is made to the ns-3 and 5g-lena documentation.

### `channels[i].channelConditionAttributes`
**Description:** Channel condition attributes for the specified channel. Each channel condition attribute is defined by an object specifying the attribute name and value.

Also in this case, the available attributes depend on the selected channel condition model.

For example, for "Default" channelCondition with ThreeGpp models, we have these common attributes (from ):

| Name | Type | Initial Value | Description |
|------|------|----------------|-------------|
| `LinkO2iConditionToAntennaHeight` | boolean | false | Specifies if the O2I condition will be determined based on the UE antenna height (if UE height is 1.5m then it is O2O, otherwise it is O2I) |
| `O2iLowLossThreshold` | double (0:1) | 1 | Specifies the ratio of low vs. high O2I penetration losses. Default value 1.0 means all losses will be low |
| `O2iThreshold` | double (0:1) | 0 | Specifies the ratio of O2I channel conditions. Default value 0 corresponds to 0 O2I losses |
| `UpdatePeriod` | Time | 0ns | Specifies the time period after which the channel condition is recalculated. If set to 0, the channel condition is never updated |

In the case of NYU models, we have these common attributes (from NYUPropagationLossModel):

| Name | Type | Initial Value | Description |
|------|------|----------------|-------------|
| `UpdatePeriod` | Time | 0ms | Specifies the time period after which the channel condition is recalculated. If set to 0, the channel condition is never updated |

While for NLOS, LOS, and Buildings models, we do not have specifiable attributes.


### `channels[i].phasedSpectrumAttributes`
**Description:** Phased spectrum attributes for the specified channel. Each phased spectrum attribute is defined by an object specifying the attribute name and value.

Here we can specify attributes for the Spectrum PropagationLossModel. In particular, however, there are no useful attributes associated with these models.
The possibility to use this functionality derived from the 5g-lena nr helper is still left open.

### `channels[i].bands`
**Type:** `array`
**Description:** List of operation bands for the specified NR channel. Each band can be configured as contiguous or non-contiguous.

Each band object structure depends on its `type`:

#### Contiguous Band
**Type:** `contiguous`

| Parameter | Type | Description |
|-----------|------|-------------|
| `type` | string | Must be `contiguous`. |
| `carrier` | object | Configuration of the single carrier. |

#### Non-Contiguous Band
**Type:** `non-contiguous`

| Parameter | Type | Description |
|-----------|------|-------------|
| `type` | string | Must be `non-contiguous`. |
| `carriers` | array | List of carrier configurations. |

#### Carrier Configuration
Each carrier object (inside `carrier` or `carriers`) has the following parameters:

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `centralFrequency` | double | 28e9 | Central frequency in Hz. |
| `bandwidth` | double | 100e6 | Bandwidth in Hz. |
| `numComponentCarriers` | uint8_t | 1 | Number of component carriers. |
| `numBandwidthParts` | uint8_t | 1 | Number of bandwidth parts. |

**Example:**
```json
"bands": [
  {
    "type": "contiguous",
    "carrier": {
      "centralFrequency": 28e9,
      "bandwidth": 100e6,
      "numComponentCarriers": 1,
      "numBandwidthParts": 2
    }
  },
  {
    "type": "non-contiguous",
    "carriers": [
      {
         "centralFrequency": 30e9,
         "bandwidth": 50e6
      },
      {
         "centralFrequency": 30.1e9,
         "bandwidth": 50e6
      }
    ]
  }
]
```

### `phyLayer[0].scheduler`
**Description:** NR scheduler configuration.

Example of scheduler configuration:

```json
"scheduler": : {
  "type": "ns3::NrMacSchedulerOfdmaPF",
  "attributes": [
    {
      "name": "HarqEnabled",
      "value": true
    }
  ]
}
```

In this parameter, we set how to define the scheduler to use for radio resource management. We can choose from various schedulers available in 5g-lena:

| Scheduler Type (ns-3 Class)   | Family | Algorithm Logic    | Description                                                                                                                                                          |
|--------------------------------|----------|--------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| ns3::NrMacSchedulerOfdmaRR     | OFDMA    | Round Robin (RR)         | Assigns resources to UEs in turn, cyclically. Guarantees maximum fairness but does not optimize total throughput or channel quality.               |
| ns3::NrMacSchedulerOfdmaPF     | OFDMA    | Proportional Fair (PF)   | Seeks a compromise between fairness and throughput. Assigns resources based on the ratio between instantaneous channel quality and the user's historical average throughput. |
| ns3::NrMacSchedulerOfdmaMR     | OFDMA    | Max Rate (MR)            | Assigns resources to the UE with the absolute best channel. Maximizes cell throughput but starves edge users (minimum fairness).                     |
| ns3::NrMacSchedulerOfdmaQos    | OFDMA    | Quality of Service (QoS) | Prioritizes users based on QoS requirements (e.g., QoS Flow priority). Ideal for mixed scenarios with voice, video, and data traffic.                       |
| ns3::NrMacSchedulerOfdmaRandom | OFDMA    | Random                   | Assigns resources purely randomly. Mainly used for debug or baseline purposes.                                                                    |
| ns3::NrMacSchedulerOfdmaAi     | OFDMA    | AI / External            | Interface to connect external learning agents (e.g., via ns3-ai) to make scheduling decisions based on Machine Learning.                      |
| ns3::NrMacSchedulerTdmaRR      | TDMA     | Round Robin (RR)         | TDMA version of Round Robin. Assigns the entire slot to users in turn.                                                                                            |
| ns3::NrMacSchedulerTdmaPF      | TDMA     | Proportional Fair (PF)   | TDMA version of Proportional Fair.                                                                                                                                 |
| ns3::NrMacSchedulerTdmaMR      | TDMA     | Max Rate (MR)            | TDMA version of Max Rate.                                                                                                                                          |
| ns3::NrMacSchedulerTdmaQos     | TDMA     | Quality of Service (QoS) | TDMA version of QoS scheduler.                                                                                                                                   |
| ns3::NrMacSchedulerTdmaRandom  | TDMA     | Random                   | TDMA version of random scheduler.                                                                                                                               |
| ns3::NrMacSchedulerTdmaAi      | TDMA     | AI / External            | TDMA version for external AI agents.                                                                                                                                 |

#### Common Attributes of OFDMA Schedulers

OFDMA and TDMA schedulers share the following configurable attributes:

| Attribute Name | Type | Range/Options | Initial Value | Description |
|----------------|------|---------------|-----------------|-------------|
| `CqiTimerThreshold` | Time | -9.22337e+18ns:+9.22337e+18ns | +1e+09ns | Validity time of a CQI |
| `FixedMcsDl` | boolean | - | false | Fixes DL MCS to the value set in StartingMcsDl |
| `FixedMcsUl` | boolean | - | false | Fixes UL MCS to the value set in StartingMcsUl |
| `StartingMcsDl` | uint8_t | 0:255 | 0 | Initial MCS for DL |
| `StartingMcsUl` | uint8_t | 0:255 | 0 | Initial MCS for UL |
| `DlCtrlSymbols` | uint8_t | 0:255 | 1 | Number of symbols allocated for DL control |
| `UlCtrlSymbols` | uint8_t | 0:255 | 1 | Number of symbols allocated for UL control |
| `SrsSymbols` | uint8_t | 0:255 | 1 | Number of symbols allocated for SRS in UL |
| `EnableSrsInUlSlots` | boolean | - | true | Enables SRS transmission in UL slots (in addition to F slots) |
| `EnableSrsInFSlots` | boolean | - | true | Enables SRS transmission in F slots |
| `DlAmc` | Ptr | - | 0 | Pointer to the scheduler's DL AMC |
| `UlAmc` | Ptr | - | 0 | Pointer to the scheduler's UL AMC |
| `MaxDlMcs` | int8_t | -1:30 | -1 | Maximum MCS index for DL (-1 = no limit) |
| `EnableHarqReTx` | boolean | - | true | Enables HARQ retransmissions (max 3 if true, 0 if false) |
| `SchedLcAlgorithmType` | TypeId | - | ns3::NrMacSchedulerLcRR | Type of algorithm to assign bytes to different LCs |
| `RachUlGrantMcs` | uint8_t | 0:255 | 0 | MCS of the RACH UL grant (must be [0..15]) |
| `McsCsiSource` | enum | AVG_MCS\|AVG_SPEC_EFF\|AVG_SINR\|WIDEBAND_MCS | WIDEBAND_MCS | Source of CSI information to estimate DL MCS |

Only for OFDMA:
| Attribute Name | Type | Range/Options | Initial Value | Description |
|----------------|------|---------------|-----------------|-------------|
| `SymPerBeamType` | enum | LOAD_BASED\|ROUND_ROBIN\|PROPORTIONAL_FAIR | LOAD_BASED | Type of symbol allocation per beam |

**Notes:**
- `SymPerBeamType`: Determines how symbols are allocated among different beams (load-based, round robin, or proportionally fair)
- `McsCsiSource`: Chooses which CSI metric to use for DL MCS estimation (average MCS, average spectral efficiency, average SINR, or wideband MCS)

#### Specific Attributes of NrMacSchedulerOfdmaPF, NrMacSchedulerOfdmaQos, NrMacSchedulerTdmaPF

The Proportional Fair (PF) scheduler has additional attributes to control the balance between fairness and throughput:

| Attribute Name | Type | Range | Initial Value | Description |
|----------------|------|-------|-----------------|-------------|
| `FairnessIndex` | float | 0:1 | 1 | Index defining the PF metric (1 = traditional 3GPP PF, 0 = Round Robin in throughput) |
| `LastAvgTPutWeight` | float | 0:3.40282e+38 | 99 | Weight of the last average throughput in the average throughput calculation |

**Notes:**
- `FairnessIndex`: Controls the balance between fairness and throughput maximization. A value of 1 implements traditional Proportional Fair according to 3GPP specifications, while a value of 0 behaves like a Round Robin based on throughput
- `LastAvgTPutWeight`: Determines how much weight to give to historical average throughput versus recent measurements. Higher values give more weight to past history, making the metric more stable but less reactive to changes

#### Specific Attributes of NrMacSchedulerOfdmaAi

AI schedulers allow integration with external Machine Learning models (e.g., via ns3-ai) for intelligent scheduling decisions. They inherit all attributes from `NrMacSchedulerOfdmaQos` (or `NrMacSchedulerTdmaQos` for the TDMA version) and add:

| Attribute Name | Type | Initial Value | Description |
|----------------|------|-----------------|-------------|
| `NotifyCbDl` | Callback | NullCallback | Callback function to notify the AI model for downlink |
| `NotifyCbUl` | Callback | NullCallback | Callback function to notify the AI model for uplink |
| `ActiveDlAi` | boolean | false | Flag to activate the AI model for downlink |
| `ActiveUlAi` | boolean | false | Flag to activate the AI model for uplink |

**Notes:**
- `NotifyCbDl` and `NotifyCbUl`: Must be configured via C++ code to connect the external AI model. They cannot be set directly via JSON
- `ActiveDlAi` and `ActiveUlAi`: Control whether scheduling decisions are delegated to the AI model. If `false`, the scheduler behaves like a normal QoS scheduler
- AI schedulers are designed to integrate with frameworks like ns3-ai to implement scheduling algorithms based on reinforcement learning or other ML approaches

### `phyLayer[0].error-model`
**Type:** `array`
**Description:** Array of error model configurations for NR radio channel simulation.

The error model simulates packet losses and transmission errors based on channel conditions (SINR, MCS, etc.). It is fundamental for a realistic simulation of system performance.

**Example of single configuration (DL and UL with same model):**

```json
"error-model": [
  {
    "type": "ns3::NrEesmIrT1",
    "direction": "both",
    "amcAttributes": [
      {
        "name": "McsTable",
        "value": "NrEesmIrT1"
      }
    ]
  }
]
```

#### Error Model Parameters

| Parameter | Type | Values | Description |
|-----------|------|--------|-------------|
| `type` | string | ns-3 TypeId | Type of error model to use |
| `direction` | string | `both` \| `uplink` \| `downlink` | Direction to apply the model to (default: `both`) |
| `amcAttributes` | array | - | Array of specific attributes for AMC (Adaptive Modulation and Coding) |

**Values of `direction`:**
- `both`: Applies the same model to both downlink and uplink
- `downlink`: Applies the model only to downlink (DL)
- `uplink`: Applies the model only to uplink (UL)

#### AMC (Adaptive Modulation and Coding) Attributes

The `amcAttributes` configure the AMC module which determines the MCS (Modulation and Coding Scheme) based on the CQI:

| Attribute Name | Type | Range/Options | Initial Value | Description |
|----------------|------|---------------|-----------------|-------------|
| `NumRefScPerRb` | uint8_t | 0:12 | 1 | Number of subcarriers carrying Reference Signals per Resource Block |
| `AmcModel` | enum | ErrorModel \| ShannonModel | ErrorModel | AMC model used to assign CQI |

**Values of `AmcModel`:**
- `ErrorModel`: Uses the configured error model (e.g., NrEesmIrT1) to calculate CQI based on BLER tables
- `ShannonModel`: Uses the theoretical Shannon limit to calculate CQI (more optimistic, useful for theoretical analysis)

**Example with AMC attributes:**

```json
"error-model": [
  {
    "type": "ns3::NrEesmIrT1",
    "direction": "both",
    "amcAttributes": [
      {
        "name": "AmcModel",
        "value": "ErrorModel"
      },
      {
        "name": "NumRefScPerRb",
        "value": 1
      }
    ]
  }
]
```

**Note:** Both type and amcAttributes are optional: They can be used together or separately in separate objects in the array, depending on configuration needs.

#### Available Error Models

The error models available in 5g-lena are organized into two main branches:

##### NrEesmErrorModel Branch

Models based on EESM (Exponential Effective SINR Mapping) with HARQ support:

| Model Type | Description | HARQ Support |
|--------------|-------------|---------------|
| `ns3::NrEesmErrorModel` | Abstract base class for EESM models | - |
| `ns3::NrEesmCc` | Error model with Chase Combining (CC base class) | Chase Combining |
| `ns3::NrEesmCcT1` | EESM with Chase Combining and Type 1 tables (LDPC) | Chase Combining |
| `ns3::NrEesmCcT2` | EESM with Chase Combining and Type 2 tables (high modulations) | Chase Combining |
| `ns3::NrEesmIr` | Error model with Incremental Redundancy (IR base class) | Incremental Redundancy |
| `ns3::NrEesmIrT1` | EESM with Incremental Redundancy and Type 1 tables (LDPC) | Incremental Redundancy |
| `ns3::NrEesmIrT2` | EESM with Incremental Redundancy and Type 2 tables (high modulations) | Incremental Redundancy |

##### NrLteMiErrorModel Branch

Models based on Mutual Information, compatible with LTE:

| Model Type | Description |
|--------------|-------------|
| `ns3::NrLteMiErrorModel` | Base class for models based on Mutual Information |
| `ns3::LenaErrorModel` | Error model compatible with LENA (LTE framework) |



**Complete example with separate DL/UL configuration:**

To configure different models for downlink and uplink, add two elements to the `error-model` array with appropriate `direction`:

```json
"error-model": [
  {
    "type": "ns3::NrEesmIrT1",
    "direction": "downlink",
    "amcAttributes": []
  },
  {
    "type": "ns3::NrEesmIrT2",
    "direction": "uplink",
    "amcAttributes": [
      {"name": "NumRefScPerRb", "value": 2}
    ]
  }
]
```

**Note:** It is possible to specify multiple `error-model` configurations with different directions in the same array. If multiple configurations with the same direction are specified, the last one will overwrite the previous ones.




### `phyLayer[0].epc`
**Description:** Configuration of the EPC (Evolved Packet Core).

In general, as helpers for the epc, we have available classes: `ns3::NrPointToPointEpcHelper`, `ns3::NrPointToPointEpcHelperBase`, `ns3::NrNoBackhaulEpcHelper`.

Note that `ns3::NrPointToPointEpcHelper` and `ns3::NrPointToPointEpcHelperBase` derive from `ns3::NrNoBackhaulEpcHelper` and therefore inherit all its attributes.

Example of EPC configuration:

```json
"epc": {
  "helper": "ns3::NrPointToPointEpcHelper",
  "attributes": [
    {
      "name": "S1uLinkDelay",
      "value": "0ms"
    }
  ]
}
```

Attributes available for `ns3::NrPointToPointEpcHelper` and `ns3::NrPointToPointEpcHelperBase` (in addition to those inherited from `ns3::NrNoBackhaulEpcHelper`):

| Name | Type | Initial Value | Description |
|------|------|----------------|-------------|
| `S1uLinkDataRate` | DataRate | 10000000000bps | The data rate to be used for the next S1-U link to be created |
| `S1uLinkDelay` | Time | +0ns | The delay to be used for the next S1-U link to be created |
| `S1uLinkMtu` | uint16_t (0:65535) | 2000 | The MTU of the next S1-U link to be created. Note: due to the additional overhead of GTP/UDP/IP tunneling, an MTU larger than the end-to-end MTU you want to support is required |
| `S1uLinkPcapPrefix` | string | "s1u" | Prefix for Pcap files generated by the S1-U link |
| `S1uLinkEnablePcap` | boolean | false | Enable Pcap file generation for the S1-U link |

Here are the attributes inherited from `ns3::NrNoBackhaulEpcHelper`:

| Name | Type | Initial Value | Description |
|------|------|----------------|-------------|
| `S5LinkDataRate` | DataRate | 10000000000bps | The data rate to be used for the next S5 link to be created |
| `S5LinkDelay` | Time | +0ns | The delay to be used for the next S5 link to be created |
| `S5LinkMtu` | uint16_t (0:65535) | 2000 | The MTU of the next S5 link to be created |
| `S11LinkDataRate` | DataRate | 10000000000bps | The data rate to be used for the next S11 link to be created |
| `S11LinkDelay` | Time | +0ns | The delay to be used for the next S11 link to be created |
| `S11LinkMtu` | uint16_t (0:65535) | 2000 | The MTU of the next S11 link to be created |
| `X2LinkDataRate` | DataRate | 10000000000bps | The data rate to be used for the next X2 link to be created |
| `X2LinkDelay` | Time | +0ns | The delay to be used for the next X2 link to be created |
| `X2LinkMtu` | uint16_t (0:65535) | 3000 | The MTU of the next X2 link to be created. Note: due to some large X2 messages, a large MTU is required |
| `X2LinkPcapPrefix` | string | "x2" | Prefix for Pcap files generated by the X2 link |
| `X2LinkEnablePcap` | boolean | false | Enable Pcap file generation for the X2 link |

Note that some Prefixes are already overwritten by default in IoD-Sim to avoid conflicts between the various generated links: replacing them again could compromise the generation of reporting files.

### `phyLayer[0].beamforming`
**Description:** Beamforming configuration.

In general, as helpers for beamforming, we have available classes: `ns3::IdealBeamformingHelper`, `ns3::RealisticBeamformingHelper`.
For these helpers, we do not have particular specific attributes, but we can choose the beamforming method (or algorithm) from `ns3::IdealBeamformingAlgorithm`, `ns3::DirectPathBeamforming`, `ns3::DirectPathQuasiOmniBeamforming`, and `ns3::QuasiOmniDirectPathBeamforming`.
Also for beamforming algorithms, we do not have particular specific attributes.

Example of beamforming configuration:

```json
"beamforming": {
  "helper": "ns3::IdealBeamformingHelper",
  "method": "ns3::DirectPathBeamforming",
  "algorithmAttributes": [],
  "attributes": []
}
```

### `phyLayer[0].ueAntenna` and `gnbAntenna`
**Description:** Antenna(s) configuration for UE and gNB.

Example of UE antenna configuration:

```json
"ueAntenna": {
  "type": "ns3::IsotropicAntennaModel",
  "properties": [],
  "arrayProperties": [
    {"name": "NumRows", "value": 2},
    {"name": "NumColumns", "value": 4}
  ]
}
```

The property could be also a list of objects, in case we want to specify specific antennas for each BWP like in the example below:

```json
"ueAntenna": [
  {
    "bwpId": 0,
    "type": "ns3::IsotropicAntennaModel",
    "properties": [],
    "arrayProperties": [
      {"name": "NumRows", "value": 2},
      {"name": "NumColumns", "value": 4}
    ]
  },
  {
    "bwpId": 1,
    "type": "ns3::IsotropicAntennaModel",
    "properties": [],
    "arrayProperties": [
      {"name": "NumRows", "value": 2},
      {"name": "NumColumns", "value": 4}
    ]
  }
]
```

In Type, we can insert any antenna present on ns-3, which will be inserted into an antenna array (as defined by 5g-lena), whose configuration parameters can be specified in arrayProperties.

Specific antenna properties (other than NumRows and NumColumns) can be specified in the `properties` array and depend on the selected antenna type.

In particular, the Antenna Array consists of a `UniformPlanarArray` of antennas of the type specified in `type` and can have these attributes (in arrayProperties):

| Name | Type | Initial Value | Range | Description |
|------|------|----------------|--------|-------------|
| `AntennaHorizontalSpacing` | double | 0.5 | 0:1.79769e+308 | Horizontal spacing between antenna elements, in multiples of wavelength |
| `AntennaVerticalSpacing` | double | 0.5 | 0:1.79769e+308 | Vertical spacing between antenna elements, in multiples of wavelength |
| `BearingAngle` | double | 0 | -π:π | Orientation angle in radians |
| `DowntiltAngle` | double | 0 | -π:π | Downtilt angle in radians |
| `IsDualPolarized` | boolean | false | - | If true, dual-polarized antenna |
| `NumColumns` | uint32_t | 4 | 1:4294967295 | Horizontal dimension of the array |
| `NumHorizontalPorts` | uint32_t | 1 | 0:4294967295 | Number of horizontal ports |
| `NumRows` | uint32_t | 4 | 1:4294967295 | Vertical dimension of the array |
| `NumVerticalPorts` | uint32_t | 1 | 0:4294967295 | Number of vertical ports |
| `PolSlantAngle` | double | 0 | -π:π | Polarization slant angle in radians |

while below are the available antenna types with relative parameters:

#### ns3::IsotropicAntennaModel

Isotropic antenna that radiates uniformly in all directions. It is the simplest to configure.

| Name | Type | Initial Value | Range | Description |
|------|------|----------------|--------|-------------|
| `Gain` | double | 0 | -∞:+∞ | Antenna gain in dB |

#### ns3::CosineAntennaModel

Antenna with cosine radiation pattern, useful for modeling directional antennas with defined main lobes.

| Name | Type | Initial Value | Range | Description |
|------|------|----------------|--------|-------------|
| `HorizontalBeamwidth` | double | 120 | 0:360 | Horizontal beamwidth at 3 dB (degrees). 360° = constant gain |
| `VerticalBeamwidth` | double | 360 | 0:360 | Vertical beamwidth at 3 dB (degrees). 360° = constant gain |
| `MaxGain` | double | 0 | -∞:+∞ | Maximum gain (dB) in the pointing direction |
| `Orientation` | double | 0 | -360:360 | Antenna orientation on the x-y plane with respect to the x-axis (degrees) |


#### ns3::ParabolicAntennaModel

Parabolic antenna with directional radiation pattern, ideal for high-directivity point-to-point communications.

| Name | Type | Initial Value | Range | Description |
|------|------|----------------|--------|-------------|
| `Beamwidth` | double | 60 | 0:180 | Beamwidth at 3 dB (degrees) |
| `MaxAttenuation` | double | 20 | -∞:+∞ | Maximum attenuation (dB) of the radiation pattern |
| `Orientation` | double | 0 | -360:360 | Antenna orientation on the x-y plane with respect to the x-axis (degrees) |


#### ns3::CircularApertureAntennaModel

Circular aperture antenna that simulates the behavior of reflector antennas or arrays with defined physical aperture.

| Name | Type | Initial Value | Range | Description |
|------|------|----------------|--------|-------------|
| `AntennaCircularApertureRadius` | double | 0.5 | ≥0 | Antenna aperture radius (meters) |
| `OperatingFrequency` | double | 2e9 | >0 | Antenna operating frequency (Hz) |
| `AntennaMinGainDb` | double | -100.0 | -∞:+∞ | Minimum antenna gain (dB) |
| `AntennaMaxGainDb` | double | 1.0 | ≥0 | Maximum antenna gain (dB) |
| `ForceGainBounds` | boolean | true | - | Forces GetGainDb into the interval [AntennaMinGainDb, AntennaMaxGainDb] |

#### ns3::ThreeGppAntennaModel

Antenna based on a parabolic approximation of the main lobe radiation pattern, compliant with 3GPP standards.

| Name | Type | Initial Value | Description |
|------|------|----------------|-------------|
| `RadiationPattern` | string | "Outdoor" | 3GPP antenna radiation pattern |

**Possible values for RadiationPattern:**
- `Outdoor` - Pattern for outdoor environments
- `Indoor` - Pattern for indoor environments

### `gnbBwpManager` and `ueBwpManager`
**Description:** Bandwidth Part (BWP) Manager configuration for gNB and UE.

It is possible to specify the BWP Manager Algorithm type with the "type" field, although currently only `ns3::BwpManagerAlgorithmStatic` is available, and related attributes such as:

**Attributes of `ns3::BwpManagerAlgorithmStatic`:**

| Attribute Name | Type | Range | Initial Value | Description |
|----------------|------|-------|-----------------|-------------|
| `GBR_CONV_VOICE` | uint8_t | 0:5 | 0 | BWP index for GBR_CONV_VOICE flows (conversational voice) |
| `GBR_CONV_VIDEO` | uint8_t | 0:5 | 0 | BWP index for GBR_CONV_VIDEO flows (conversational video) |
| `GBR_GAMING` | uint8_t | 0:5 | 0 | BWP index for GBR_GAMING flows (gaming) |
| `GBR_NON_CONV_VIDEO` | uint8_t | 0:5 | 0 | BWP index for GBR_NON_CONV_VIDEO flows (non-conversational video) |
| `GBR_MC_PUSH_TO_TALK` | uint8_t | 0:5 | 0 | BWP index for GBR_MC_PUSH_TO_TALK flows (mission critical push-to-talk) |
| `GBR_NMC_PUSH_TO_TALK` | uint8_t | 0:5 | 0 | BWP index for GBR_NMC_PUSH_TO_TALK flows (non-mission critical push-to-talk) |
| `GBR_MC_VIDEO` | uint8_t | 0:5 | 0 | BWP index for GBR_MC_VIDEO flows (mission critical video) |
| `GBR_V2X` | uint8_t | 0:5 | 0 | BWP index for GBR_V2X flows (Vehicle-to-Everything) |
| `NGBR_IMS` | uint8_t | 0:5 | 0 | BWP index for NGBR_IMS flows (IP Multimedia Subsystem) |
| `NGBR_VIDEO_TCP_OPERATOR` | uint8_t | 0:5 | 0 | BWP index for NGBR_VIDEO_TCP_OPERATOR flows (operator TCP video) |
| `NGBR_VOICE_VIDEO_GAMING` | uint8_t | 0:5 | 0 | BWP index for NGBR_VOICE_VIDEO_GAMING flows (voice/video/gaming) |
| `NGBR_VIDEO_TCP_PREMIUM` | uint8_t | 0:5 | 0 | BWP index for NGBR_VIDEO_TCP_PREMIUM flows (premium TCP video) |
| `NGBR_VIDEO_TCP_DEFAULT` | uint8_t | 0:5 | 0 | BWP index for NGBR_VIDEO_TCP_DEFAULT flows (default TCP video) |
| `NGBR_MC_DELAY_SIGNAL` | uint8_t | 0:5 | 0 | BWP index for NGBR_MC_DELAY_SIGNAL flows (delay-sensitive MC signaling) |
| `NGBR_MC_DATA` | uint8_t | 0:5 | 0 | BWP index for NGBR_MC_DATA flows (mission critical data) |
| `NGBR_V2X` | uint8_t | 0:5 | 0 | BWP index for NGBR_V2X flows (non-GBR Vehicle-to-Everything) |
| `NGBR_LOW_LAT_EMBB` | uint8_t | 0:5 | 0 | BWP index for NGBR_LOW_LAT_EMBB flows (low latency eMBB) |
| `DGBR_DISCRETE_AUT_SMALL` | uint8_t | 0:5 | 0 | BWP index for DGBR_DISCRETE_AUT_SMALL flows (discrete automation small) |
| `DGBR_DISCRETE_AUT_LARGE` | uint8_t | 0:5 | 0 | BWP index for DGBR_DISCRETE_AUT_LARGE flows (discrete automation large) |
| `DGBR_ITS` | uint8_t | 0:5 | 0 | BWP index for DGBR_ITS flows (Intelligent Transport Systems) |
| `DGBR_ELECTRICITY` | uint8_t | 0:5 | 0 | BWP index for DGBR_ELECTRICITY flows (electricity distribution) |
| `GBR_LIVE_UL_71` | uint8_t | 0:5 | 0 | BWP index for GBR_LIVE_UL_71 flows (live uplink 71) |
| `GBR_LIVE_UL_72` | uint8_t | 0:5 | 0 | BWP index for GBR_LIVE_UL_72 flows (live uplink 72) |
| `GBR_LIVE_UL_73` | uint8_t | 0:5 | 0 | BWP index for GBR_LIVE_UL_73 flows (live uplink 73) |
| `GBR_LIVE_UL_74` | uint8_t | 0:5 | 0 | BWP index for GBR_LIVE_UL_74 flows (live uplink 74) |
| `GBR_LIVE_UL_76` | uint8_t | 0:5 | 0 | BWP index for GBR_LIVE_UL_76 flows (live uplink 76) |
| `DGBR_INTER_SERV_87` | uint8_t | 0:5 | 0 | BWP index for DGBR_INTER_SERV_87 flows (interactive services 87) |
| `DGBR_INTER_SERV_88` | uint8_t | 0:5 | 0 | BWP index for DGBR_INTER_SERV_88 flows (interactive services 88) |
| `DGBR_VISUAL_CONTENT_89` | uint8_t | 0:5 | 0 | BWP index for DGBR_VISUAL_CONTENT_89 flows (visual content 89) |
| `DGBR_VISUAL_CONTENT_90` | uint8_t | 0:5 | 0 | BWP index for DGBR_VISUAL_CONTENT_90 flows (visual content 90) |

**Note:** Each attribute specifies the index of the Bandwidth Part (BWP) to which flows of the respective QCI (Quality of Service Class Identifier) type should be forwarded. The value must be between 0 and 5, corresponding to the configured BWP index.

Example of BWP Manager configuration:

```json
"gnbBwpManager": {
  "type": "ns3::BwpManagerAlgorithmStatic",
  "attributes": [
    {
      "name": "NGBR_LOW_LAT_EMBB",
      "value": 0
    }
  ]
}
```

### `phyLayer[0].handover`
**Description:** Handover algorithm configuration.

It is possible to specify the handover algorithm type and its attributes.
Common algorithms include:

| Algorithm | Trigger | Standard |
|-----------|---------|----------|
| `ns3::NrNoOpHandoverAlgorithm` | none (no handover) | - |
| `ns3::NrA3RsrpHandoverAlgorithm` | event A3 on the RSRP measured and reported by the UE | yes (5G-LENA) |
| `ns3::NrLocationHandoverAlgorithm` | event D1 on the distance from the beam centers, optionally with event A3 | emulated (Rel-17 NTN) |
| `ns3::NrSinrDistanceHandoverAlgorithm` | SNR estimated by the simulator for every gNB (genie aided) | no |

All of them hand the UE over through X2, so the gNBs must be connected with X2 links (e.g. `fullMeshX2Links`). The `leo-nr-multibeam-handover-*.json` scenarios run the same constellation with each of the standard ones.

#### `ns3::NrA3RsrpHandoverAlgorithm`
**Description:** The 5G-LENA RSRP based handover. The UE evaluates event A3 (neighbour RSRP better than the serving one by `Hysteresis`, for `TimeToTrigger`) on its L3-filtered measurements and reports it; the gNB hands it over to the strongest reported neighbour. Main attributes: `Hysteresis` (dB, default 3.0), `TimeToTrigger` (default 256ms), `MinTargetRsrpDbm`, `MinTargetRsrqDb`.

**Example:**
```json
"handover": {
  "algorithm": "ns3::NrA3RsrpHandoverAlgorithm",
  "attributes": [
    { "name": "Hysteresis", "value": 3.0 },
    { "name": "TimeToTrigger", "value": "256ms" }
  ]
}
```

#### `ns3::NrLocationHandoverAlgorithm`
**Description:** Location based handover after event D1 of 3GPP Rel-17 (TS 38.331 5.5.4.15a, `condEventD1` in conditional handover), alone or together with event A3.

Each cell has a *reference location*: by default its **beam center**, the point where the boresight of its antenna, as set by its [`directivity`](#netdevicesidirectivity), meets the Earth surface. With `earth-centered` directivity it is the sub-satellite point and moves with the satellite (an Earth-moving cell); with `point` directivity it is that point (an Earth-fixed cell); `bearingOffset` and `downtiltOffset` are taken into account. A gNB with no directivity is assumed nadir pointing, a terrestrial (non geocentric) gNB has its own position as reference. The beam center needs the `SPHERE` Earth model, as the `earth-centered` directivity does.

The handover towards a candidate cell is triggered when, for the whole `TimeToTrigger`,

```
Ml1 - HysteresisLocation > DistanceThreshFromReference1   AND   Ml2 + HysteresisLocation < DistanceThreshFromReference2
```

where `Ml1` is the distance of the UE from the reference location of the serving cell and `Ml2` from that of the candidate. Only gNBs of the same network in line of sight of the UE (see the [Earth occlusion filter](#earth-occlusion-filter)) are candidates.

| `Mode` | Handover when | Target |
|--------|---------------|--------|
| `location` | D1 holds | candidate with the closest reference location |
| `location+rsrp` | D1 holds **and** the UE reports event A3 (RSRP) for the same candidate | candidate with the strongest reported RSRP |

In `location+rsrp` mode the UE evaluates and reports A3 exactly as with `NrA3RsrpHandoverAlgorithm` (reports every 240 ms while it holds, and when it leaves): the location condition restricts where the handover can happen, the radio one decides when.

**Differences from the standard.** 5G-LENA has neither event D1 nor conditional handover, and they are not patched in. So D1 is evaluated by the serving gNB, every `EvaluationPeriod`, on the true position of the UE (as a UE with an exact GNSS fix reporting it at that period would allow), and the handover is a regular network triggered X2 handover: the target cells are not prepared in advance, and the UE does not execute the handover on its own. The *when* and *towards which cell* of the handover follow the standard conditions; the signalling and the robustness gain of conditional handover are not modelled.

| Name | Type | Default | Description |
|------|------|---------|-------------|
| `Mode` | enum | `location` | `location` or `location+rsrp` |
| `ReferenceLocation` | enum | `beam-center` | `beam-center` or `nadir` (point below the gNB, ignoring the antenna) |
| `DistanceThreshFromReference1` | double | 0 | Thresh1 [m]: minimum distance of the UE from the serving reference location |
| `DistanceThreshFromReference2` | double | max | Thresh2 [m]: maximum distance of the UE from the candidate reference location |
| `HysteresisLocation` | double | 0 | Hysteresis of D1 [m] |
| `TimeToTrigger` | Time | 256ms | Time to trigger of D1 |
| `EvaluationPeriod` | Time | 100ms | How often D1 is evaluated |
| `A3Hysteresis` | double | 3.0 | Hysteresis of A3 [dB] (`location+rsrp`); a negative value is applied as A3 offset |
| `A3TimeToTrigger` | Time | 256ms | Time to trigger of A3 (`location+rsrp`) |

A reasonable starting point is a `DistanceThreshFromReference1` of about half the distance between adjacent beam centers, and a `DistanceThreshFromReference2` a little larger than it, so that the UE leaves a beam once past its edge, for a beam it is well inside.

**Example:**
```json
"handover": {
  "algorithm": "ns3::NrLocationHandoverAlgorithm",
  "attributes": [
    { "name": "Mode", "value": "location+rsrp" },
    { "name": "ReferenceLocation", "value": "beam-center" },
    { "name": "DistanceThreshFromReference1", "value": 130e3 },
    { "name": "DistanceThreshFromReference2", "value": 280e3 },
    { "name": "HysteresisLocation", "value": 10e3 },
    { "name": "TimeToTrigger", "value": "256ms" },
    { "name": "A3Hysteresis", "value": 3.0 },
    { "name": "A3TimeToTrigger", "value": "256ms" }
  ]
}
```

#### `ns3::NrSinrDistanceHandoverAlgorithm`
**Description:** Genie-aided handover. It is woken up by event A3 on RSRP (with `Threshold` as hysteresis and `TimeToTrigger`), but then ignores the content of the UE report: it estimates itself the SNR of every gNB in line of sight of the UE (the others neither as candidates nor as interferers), keeps those meeting the minimum SNR that `DistanceSinrTable` sets for their distance, and hands the UE over to the best one if it beats the serving gNB by `Threshold` (or if the serving gNB no longer qualifies). With several BWPs, each gNB counts with its best one. It relies on knowledge a real network does not have, so it is not a 3GPP handover.

It requires the following attributes:

| Name | Type | Initial Value | Description |
|------|------|----------------|-------------|
| `Threshold` | double | 2.0 | Hysteresis threshold (in dB) for switching gNBs. The target gNB SINR must be greater than the serving gNB SINR by this threshold. |
| `DistanceSinrTable` | string | "" | A formatted table mapping the maximum distance to the minimum SINR required. Format: `maxDist1:minSinr1|maxDist2:minSinr2`. |
| `TimeToTrigger` | Time | 256ms | Time to trigger of the A3 (RSRP) event that wakes the algorithm up. |
| `HandoverDelay` | Time | 0s | Artificial delay added before triggering the handover. Only one handover per UE is pending at a time, and it is dropped if, when the delay expires, the UE is no longer connected normally to the same gNB or the target is out of its sight. |


**Example:**
```json
"handover": {
  "algorithm": "ns3::NrSinrDistanceHandoverAlgorithm",
  "attributes": [
    {
      "name": "DistanceSinrTable",
      "value": "500000:-20.0|1000000:-10.0"
    },
    {
      "name": "Threshold",
      "value": 3.0
    }
  ]
}
```

### `phyLayer[0].channelAccessManager`
**Description:** Channel Access Manager configuration for UE and gNB.

It is possible to specify the channel access manager type and its attributes for both UE and gNB.

**Example:**
```json
"channelAccessManager": {
  "ue": {
    "type": "ns3::NrAlwaysOnAccessManager",
    "attributes": []
  },
  "gnb": {
    "type": "ns3::NrAlwaysOnAccessManager",
    "attributes": []
  }
}
```

### `phyLayer[0].uePhyAttributes` and `gnbPhyAttributes`
**Description:** Physical attributes specific to UE and gNB.

Attributes available for `uePhyAttributes`:

| Name | Type | Range | Initial Value | Description |
|------|------|-------|-----------------|-------------|
| `TxPower` | double | -1.79769e+308:1.79769e+308 | 2 | Transmission power in dBm |
| `NoiseFigure` | double | -1.79769e+308:1.79769e+308 | 5 | Loss (dB) in signal-to-noise ratio due to non-idealities in the receiver |
| `PowerAllocationType` | enum | UniformPowerAllocBw\|UniformPowerAllocUsed | UniformPowerAllocUsed | Type of power allocation on RBs |
| `LBTThresholdForCtrl` | Time | -9.22337e+18ns:+9.22337e+18ns | +25000ns | Threshold to consider the channel free for control transmission |
| `TbDecodeLatency` | Time | -9.22337e+18ns:+9.22337e+18ns | +100000ns | Transport block decoding latency |
| `EnableUplinkPowerControl` | boolean | - | false | Enables uplink power control |
| `WbPmiUpdateInterval` | Time | -9.22337e+18ns:+9.22337e+18ns | +1e+07ns | Wideband PMI update interval |
| `SbPmiUpdateInterval` | Time | -9.22337e+18ns:+9.22337e+18ns | +2e+06ns | Subband PMI update interval |
| `AlphaCovMat` | double | 0:1 | 1 | Alpha parameter for interference covariance matrix calculation |
| `CsiImDuration` | uint8_t | 1:12 | 1 | CSI-IM duration in number of OFDM symbols |
| `UeMeasurementsFilterPeriod` | Time | -9.22337e+18ns:+9.22337e+18ns | +2e+08ns | Filtering period for UE measurements |
| `EnableRlfDetection` | boolean | - | true | Enables RLF (Radio Link Failure) detection |

Attributes available for `gnbPhyAttributes`:

| Name | Type | Range | Initial Value | Description |
|------|------|-------|-----------------|-------------|
| `RbOverhead` | double | 0:0.5 | 0.04 | Overhead in calculating the number of usable RBs |
| `TxPower` | double | -1.79769e+308:1.79769e+308 | 4 | Transmission power in dBm |
| `NoiseFigure` | double | -1.79769e+308:1.79769e+308 | 5 | Loss (dB) in signal-to-noise ratio due to non-idealities in the receiver |
| `PowerAllocationType` | enum | UniformPowerAllocBw\|UniformPowerAllocUsed | UniformPowerAllocUsed | Type of power allocation: uniform over the entire band or on used RBs |
| `N0Delay` | uint32_t | 0:1 | 0 | Minimum processing delay to decode DL DCI and DL data |
| `N1Delay` | uint32_t | 0:4 | 2 | Minimum delay (UE side) from end of DL data reception to start of ACK/NACK transmission |
| `N2Delay` | uint32_t | 0:4 | 2 | Minimum processing delay to decode UL DCI and prepare UL data |
| `TbDecodeLatency` | Time | -9.22337e+18ns:+9.22337e+18ns | +100000ns | Transport block decoding latency |
| `Numerology` | uint16_t | 0:65535 | 0 | The 3GPP numerology to use |
| `SymbolsPerSlot` | uint16_t | 0:65535 | 14 | Number of symbols in a slot |
| `Pattern` | string | - | F\|F\|F\|F\|F\|F\|F\|F\|F\|F\| | Slot pattern |
| `CsiRsModel` | enum | CsiRsPerUe\|CsiRsPerBeam | CsiRsPerUe | Type of CSI-RS model: per UE or per beam |
| `CsiRsPeriodicity` | uint16_t | 0:65535 | 10 | Default CSI periodicity in number of slots |
| `SameNodeInterference` | boolean | - | true | If false, transmissions from devices on the same node do not create interference |

**Note:** From the `Pattern` attribute we can define the slot pattern in terms of Downlink (D), Uplink (U), and Flexible (F). For example, a pattern of "DDFU" indicates that the first two slots are Downlink, the third is Flexible, and the fourth is Uplink.

**Example:**
```json
"uePhyAttributes": [
  {"name": "TxPower", "value": 23.0},
  {"name": "EnableUplinkPowerControl", "value": false}
]
```

### Complete NR PHY Layer Configuration Example
Here is a complete example of NR physical layer configuration in JSON format:
```json
"phyLayer": [
   {
      "type": "nr",
      "channels": [
        {
          "scenario": "NTN-Suburban",
          "conditionModel": "Default",
          "propagationModel": "ThreeGpp",
          "pathlossAttributes": [
            {
              "name": "ShadowingEnabled",
              "value": false
            }
          ],
          "channelConditionAttributes": [
            {
              "name": "UpdatePeriod",
              "value": "100ms"
            }
          ],
          "bands": [
            {
              "type": "contiguous",
              "carrier": {
                "centralFrequency": 28e9,
                "bandwidth": 10e6,
                "numComponentCarriers": 1
              }
            }
          ]
        }
      ],
      "epc": {
        "helper": "ns3::NrPointToPointEpcHelper",
        "attributes": [
          {
            "name": "S1uLinkDelay",
            "value": "0ms"
          }
        ]
      },
      "beamforming": {
        "helper": "ns3::IdealBeamformingHelper",
        "method": "ns3::DirectPathBeamforming",
        "algorithmAttributes": [],
        "attributes": []
      },
      "ueAntenna": {
        "type": "ns3::IsotropicAntennaModel",
        "arrayProperties": [
          {
            "name": "NumRows",
            "value": 2
          },
          {
            "name": "NumColumns",
            "value": 4
          }
        ]
      },
      "gnbAntenna": {
        "type": "ns3::IsotropicAntennaModel",
        "arrayProperties": [
          {
            "name": "NumRows",
            "value": 4
          },
          {
            "name": "NumColumns",
            "value": 8
          }
        ]
      },
      "gnbBwpManager": {
        "attributes": [
          {
            "name": "NGBR_LOW_LAT_EMBB",
            "value": 0
          }
        ]
      },
      "ueBwpManager": {
        "attributes": [
          {
            "name": "NGBR_LOW_LAT_EMBB",
            "value": 0
          }
        ]
      },
      "uePhyAttributes": [
        {
          "name": "TxPower",
          "value": 180.0
        },
        {
          "name": "EnableUplinkPowerControl",
          "value": false
        }
      ],
      "gnbPhyAttributes": [
        {
          "name": "TxPower",
          "value": 180.0
        }
      ]
    }
]
```

## NR MAC and Network Layer

NR includes the management of the MAC and network layer, aggregated by 1 single module, which is already configured with the physical layer, moreover the IPs used are hardcoded within the NS3 code therefore they are not configurable via JSON.

It is therefore sufficient to add the following configuration inside the NR network device to enable the MAC and network layer:
```json
"macLayer": [
  {
    "type": "nr"
  }
],
"networkLayer": [
  {
    "type": "ipv4",
    "address": "7.0.0.0",
    "mask": "255.0.0.0",
    "gateway": "7.0.0.1"
  }
]
```

Even if you try to set the network layer to addresses other than 7.0.0.0/8, these will be ignored and overwritten with the hardcoded addresses of 5g-lena.

## UE and gNB Configuration in IoD-Sim with NR

When we go to configure the various network devices, it is possible to configure the NR netdevice through the following parameters as in the example below.

```json
"netDevices": [
  {
    "type": "nr",
    "networkLayer": 0, // ID of the nr layer
    "role": "UE", // Role: UE or gNB
    "channelId": 0, // Optional: Channel ID to use (default: 0)
    "channelBands": [
      {
        "bwpId": 0
      },
      {
        "ccId": 0,
        "bwpId": 1
      },
      {
        "ccId": 1,
      }
    ], // Optional: List of ids of part of rge band to use (default: all)
    "qosFlows": [
      {
        "type": "NGBR_LOW_LAT_EMBB"
      }
    ],
    "antennaModel": {
      "type": "ns3::IsotropicAntennaModel",
      "arrayProperties": [
        {
          "name": "NumRows",
          "value": 2
        },
        {
          "name": "NumColumns",
          "value": 4
        }
      ],
      "properties": [
        {
          "name": "Gain",
          "value": 10
        }
      ]
    },
    "phy": [
      {
        "bwpId": 0, // Optional, if not specified, this is applied to all BWPs
        "name": "TxPower",
        "value": 23.0
      }
    ],
    "directivity": {
        "mode": "nearest-gnb"
    }
  }
]
```

As you can see, it is possible to specify the QoS Flow you want to use among those supported by 5g-lena.

It is possible to specify attributes in the physical layer specific to that NR netdevice: the attribute is applied to a particular BWP if specified, otherwise to all BWPs of the device. The supported attributes are the same as those listed in the previous section for `uePhyAttributes` and `gnbPhyAttributes`.

Furthermore, using the `antennaModel` parameter, it is possible to specify the antenna model of the device with the same kind of attributes as the `ueAntenna` and `gnbAntenna` parameters. This parameter can be either a single object or an array of objects to set custom antenna properties for specific Bandwidth Parts using the `bwpId` property.

### `netDevices[i].channelId`
**Type:** `uint32_t`
**Default:** `0`
**Description:** The ID of the channel to which the device will tune. This corresponds to the index of the channel configuration in the `channels` array.

The terrestrial channels (`UMa`, `UMi`, `RMa`, `InH`) also work with geocentric mobility models: heights are taken as the geographic altitude of each end, and the 2D distance from their true ECEF distance, as the TR 38.901 formulas expect.

### `netDevices[i].channelBands`
**Type:** `array[uint32_t]`
**Default:** `[]` (all bands)
**Description:** A list of filters of the bands within the selected channel that the device should use. If empty or not specified, the device will be configured to use all available bands in the channel.
Each filter is composed of a `ccId` and `bwpId`. The `ccId` is the ID of the component carrier and the `bwpId` is the ID of the bandwidth part. The `ccId` is optional and if not specified, any CC is accepted. The `bwpId` is optional and if not specified, any BWP is accepted.

### `netDevices[i].directivity`
**Description:** Configuration of the initial antenna pointing direction. This can be configured as a single object (applied to all bandwidth parts) or as an array of objects to specify tilted directivity for each BWP independently using the `bwpId` property.
- `mode`: Directivity mode string. Options:
  - `nearest-gnb`: Points towards the nearest gNB (only for UE).
  - `serving-gnb`: Points towards the currently connected gNB (only for UE).
  - `nearest-ue`: Points towards the nearest UE (only for gNB).
  - `earth-centered`: Points towards the center of the Earth (0,0,0).
  - `point`: Points towards a specific fixed coordinate.
  - `node`: Points towards a specific node in the simulation at each instant.
- `key`: (Only for `mode="node"`) The type of node target. Options: `leo-sats`, `nodes`, `vehicles`, `drones`, `zsps`, `remotes`, `backbone`.
- `index`: (Only for `mode="node"`) The index of the node in the container (0, 1, ...).
- `coordinates`: Coordinate system for `point` mode (default: `geocentric`, optional `geographic`).
- `position`: Coordinates [x, y, z] for `point` mode.
- `precision`: Update interval for directivity (e.g., "100ms"). Default: `"100ms"`. A mode with nothing to point at yet, such as `nearest-ue` on a gNB configured before its UEs, keeps retrying at this interval.

For NR devices the panel is normally steered electronically by the beamforming, so only the antenna element is pointed. The TR 38.901 sector element (`ns3::ThreeGppAntennaModel`) has no orientation of its own, so for it the whole panel is rotated instead, broadside towards the target. To model a fixed sector, point it at a ground point: for a 25 m mast with 12 deg downtilt, the point about 118 m away at the sector azimuth.

**Example (Node Mode):**
```json
"directivity": {
  "mode": "node",
  "key": "leo-sats",
  "index": 0,
  "precision": "100ms"
}
```

**Properties:**

| Name | Type | Options | Description |
|------|------|---------|-------------|
| `bwpId` | uint32_t | - | The ID of the bandwidth part this directivity applies to (when used in an array). |
| `mode` | string | `nearest-gnb`, `serving-gnb`, `nearest-ue`, `earth-centered`, `point` | The directivity mode. |
| `coordinates` | string | `geocentric`, `geographic` | Coordinate system for `point` mode (optional). |
| `position` | array | `[x, y, z]` | Target position for `point` mode (optional). |
| `downtiltOffset` | double | - | Static elevation offset in degrees (optional). |
| `bearingOffset` | double | - | Static azimuth offset in degrees (optional). |
| `offsetFrame` | string | `ecef`, `enu`, `orbital` | Frame in which `bearingOffset` and `downtiltOffset` are applied. Default: `ecef`. |
| `precision` | string | - | The update interval (e.g., "100ms", "1s"). Default: "100ms". |

**Offset frames:**
- `ecef` (default): `bearingOffset` is added to the ECEF azimuth of the pointing direction and `downtiltOffset` is subtracted from its ECEF elevation. The bearing rotates the beam about the Earth axis, so for a node at latitude φ the actual east-west tilt is only about `bearingOffset · cos φ`, and it degenerates over the poles.
- `enu`: both offsets are true angles in the plane normal to the pointing direction. Positive `bearingOffset` tilts the beam towards west, positive `downtiltOffset` towards south. A multibeam grid keeps its shape at any latitude and stays aligned with north-south and east-west.
- `orbital`: same as `enu`, but the axes follow the node's velocity. Positive `bearingOffset` tilts the beam backwards along the track, positive `downtiltOffset` towards the right of the track seen from above. The grid stays rigid with the satellite along the whole orbit. It needs a mobility model with a geocentric velocity (`GeoLeoOrbitMobility`, `GeoConstantVelocityMobility`); a node at rest falls back to `enu`.

Over the equator, for a node moving east, the three frames coincide.

**Example (beam of a multibeam satellite, grid rigid with the orbit):**
```json
"directivity": [{
  "mode": "earth-centered",
  "bearingOffset": 4.42,
  "downtiltOffset": -4.42,
  "offsetFrame": "orbital"
}]
```

**Modes:**
- `serving-gnb`: The antenna points to the currently connected (serving) gNB. If the UE is not connected or the serving gNB cannot be found, it falls back to `nearest-gnb` behavior. This mode is specific to `NR` UEs and ensures beam alignment after handovers.
- `nearest-gnb`: The antenna constantly points to the nearest gNB (considering only gNBs of the same `networkLayer` ID). This mode is specific to `NR` devices.
- `nearest-ue`: The antenna constantly points to the nearest UE (considering only UEs of the same `networkLayer` ID). This mode is specific to `NR` devices.
- `earth-centered`: The antenna points towards the center of the earth (0, 0, 0).
- `point`: The antenna points towards a fixed point specified by `position` and `coordinates`.

### `netDevices[i].outputLinks`
**Description:** Configuration of output links for BWP routing.

This optional parameter allows defining a mapping for routing control messages between Bandwidth Parts (BWPs). It is useful when control messages generated in one BWP need to be transmitted on another BWP.

**Example:**
```json
"outputLinks": [
  {
    "sourceBwp": 0,
    "targetBwp": 1
  }
]
```

**Properties:**

| Name | Type | Description |
|------|------|-------------|
| `sourceBwp` | uint32_t | The ID of the source BWP from which messages originate. |
| `targetBwp` | uint32_t | The ID of the target BWP to which messages are routed. |

**Note:** This configuration applies to both gNB and UE devices. It utilizes the `SetOutputLink` method of the `BwpManager`.

---
### `netDevices[i].rrcAttributes`
**Description:** List of attributes to configure on the RRC layer of the NetDevice.

**Example:**
```json
"rrcAttributes": [
  {
    "name": "AdmitHandoverRequest",
    "value": "true"
  }
]
```

**Properties:**

| Name | Type | Description |
|------|------|-------------|
| `name` | string | The name of the RRC attribute to set. |
| `value` | string | The value of the attribute. |

---
### `netDevices[i].x2Links`
**Description:** List of other gNB nodes to establish an X2 interface with. This is useful for configuring neighbor relations for handovers and coordination.

**Example:**
```json
"x2Links": [
  {
    "key": "leo-sats",
    "index": 1
  },
  {
    "key": "nodes",
    "index": 0
  }
]
```

**Properties:**

| Name | Type | Description |
|------|------|-------------|
| `key` | string | The key of the node container (e.g., "leo-sats", "nodes", "vehicles"). |
| `index` | uint32_t | The index of the node within the specified container. |

---

## Vehicles on Earth

### Basic Structure
```json
"vehicles": [
  {
    "netDevices": [...],
    "mobilityModel": {...},
    "applications": [...]
  }
]
```
Vehicles in general act like normal nodes, therefore they support all parameters, but are tracked separately for convenience of use and to log changes in their positions separately.

In particular, however, we focus the detail on the constant velocity geocentric model created specifically for ground vehicles:

### `vehicles[n].mobilityModel`
**Description:** Mobility model of the vehicle on earth.

```json
"mobilityModel": {
  "name": "ns3::GeoConstantVelocityMobility",
  "attributes": [
    {"name": "InitialLatitude", "value": 19.5},
    {"name": "InitialLongitude", "value": 1.5},
    {"name": "Altitude", "value": 0.0},
    {"name": "Speed", "value": 30.0},
    {"name": "Azimuth", "value": 45.0}
  ]
}
```

| Parameter | Type | Description |
|-----------|------|-------------|
| `InitialLatitude` | number | Initial latitude in degrees (-90 to +90) |
| `InitialLongitude` | number | Initial longitude in degrees (-180 to +180) |
| `Altitude` | number | Altitude in meters (0 for surface) |
| `Speed` | number | Speed in m/s |
| `Azimuth` | number | Direction of movement in degrees (0-360) |

### `vehicles[n].mobilityModel` (TraceBased)
**Description:** Mobility model based on real or pre-recorded geographical traces.

```json
"mobilityModel": {
  "name": "ns3::TraceBasedMobilityModel",
  "attributes": [
    {"name": "TraceFile", "value": "scenarios/traces/milan-traffic.trace"},
    {"name": "DeviceId", "value": "vehicle-42"},
    {"name": "Precision", "value": "1s"}
  ]
}
```

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `TraceFile` | string | `""` | Path to the trace file (`.trace`, which is internally a `.tar.gz` architecture containing compressed CSVs). |
| `DeviceId` | string | `""` | The unique Device ID contained within the trace file to track for this specific node. |
| `Precision` | string | `"1s"` | The time precision with which to compute position updates. `0` means arbitrary precision. |

This model requires external setup through a `.trace` (that is a `.gz.tar` non-standard format) trace file. It is generally not configured manually per generic vehicle object but instead generated automatically using the `!traceMobility` helper generative command which automatically injects all the properties (`DeviceId`, `TraceFile`) autonomously.

### Generative Command: `!traceMobility`
**Description:** Automates the creation of vehicles and their mobility models by reading a `.trace` trace file (containing compressed `nodes.csv.gz` and `traces.csv.gz`), effectively iterating and duplicating the JSON block for each traced node avoiding manual setup.

**Parameters:**
- `file` (string): The path to the `.trace` trace file.
- `blacklist` (array of strings, optional): Nodes by ID to exclude from creation.
- `whitelist` (array of strings, optional): Nodes by ID to explicitly include (excluding all others).

**Example:**
```json
"vehicles": [
  {
    "!traceMobility": {
      "file": "scenarios/traces/milan-traffic.tar.gz",
      "blacklist": ["bus-10", "tram-2"]
    },
    // The following properties will be cloned for each tracked vehicle
    "phyLayer": [
      {
        "type": "nr"
      }
    ]
  }
]
```

---

## LEO Satellites

### Basic Structure
```json
"leo-sats": [
  {
    "netDevices": [...],
    "mobilityModel": {...},
    "applications": []
  }
]
```

Similarly, LEO satellites are also nodes with all standard parameters, but their orbital mobility is tracked separately.
Furthermore, also in this case we see specifically the geocentric mobility model for LEO satellites:


### `leo-sats[n].mobilityModel`
**Description:** LEO orbital mobility model.

```json
"mobilityModel": {
  "name": "ns3::GeoLeoOrbitMobility",
  "attributes": [
    {"name": "Altitude", "value": 400.0},
    {"name": "Inclination", "value": 20.0},
    {"name": "Longitude", "value": 0.0},
    {"name": "Offset", "value": 0.0},
    {"name": "RetrogradeOrbit", "value": false}
  ]
}
```

| Parameter | Type | Description |
|-----------|------|-------------|
| `Altitude` | number | Orbital altitude in km |
| `Inclination` | number | Orbital inclination in degrees (0-180) |
| `Longitude` | number | Longitude of the ascending node in degrees |
| `Offset` | number | Orbital offset (phase offset) in degrees |
| `RetrogradeOrbit` | boolean | If `true`, retrograde orbit |

### `leo-sats[n].mobilityModel` (SGP4)
**Description:** LEO orbital mobility model utilizing Simplified General Perturbations-4 (SGP4) and Two-Line Elements (TLE) data for precise dynamic positioning.

```json
"mobilityModel": {
  "name": "ns3::GeoSgp4MobilityModel",
  "attributes": [
    {"name": "TleElement1", "value": "1 44235U 19029A   26078.00000000  .00000000  00000-0  00000-0 0  9990"},
    {"name": "TleElement2", "value": "2 44235  53.0000   0.0000 0001000   0.0000   0.0000 15.00000000    01"},
    {"name": "Sgp4TimeReference", "value": "now"}
  ]
}
```

| Parameter | Type | Description |
|-----------|------|-------------|
| `TleElement1` | string | The first row of the TLE data |
| `TleElement2` | string | The second row of the TLE data |
| `Sgp4TimeReference` | string | Temporal alignment reference (e.g., "now", "2026-03-28T12:00:00Z") |

### Generative Command: `!constellation`
**Description:** Automates the creation of complex satellite constellations. Instead of specifying hundreds of singular `leo-sats` blocks manually, this generative macro parses multiple nodes structurally.

It supports three generation modes: `file` (working with TLE datasets), `uniform-orbits` and `one` (a single satellite on an explicit orbit).

#### Distribution: `file`
Downloads OR reads a TLE payload file, assigning the SGP4 mobility model automatically to each satellite entry found within.

**Parameters:**
- `distribution` (string): Must be `"file"`.
- `file` (string): The local file path or the HTTPS URL to a `.txt` format TLE dataset (e.g., Celestrak).
- `tleTimeReference` (string): Time alignment reference (e.g., `"now"`).
- `model` (string): Underlying mobility model to configure (usually `"sgp4"`).

**Example (Starlink Live Fetching):**
```json
"leo-sats": [
  {
    "!constellation": {
      "distribution": "file",
      "file": "https://celestrak.org/NORAD/elements/supplemental/sup-gp.php?FILE=starlink&FORMAT=tle",
      "tleTimeReference": "now",
      "model": "sgp4"
    },
    // The following properties will be cloned for each satellite
    "phyLayer": [
      {
        "type": "nr"
      }
    ]
  }
]
```

#### Distribution: `uniform-orbits`
Generates satellites distributed uniformly across a given number of orbital planes using the mathematical `GeoLeoOrbitMobility` model.

**Parameters:**
- `distribution` (string): Must be `"uniform-orbits"`.
- `orbits` (array): Array defining specific uniform orbit blocks. Each block specifies: `height`, `inclination`, `orbits-per-longitude`, `sats-per-orbit`, and optionally `retrograde-orbit`.
- `origin` (object, optional): Overrides the scenario-wide `origin` for this constellation only. It can also be set inside a single orbit block (or inside `orbit` for the `one` distribution) to anchor just that block. See [Anchoring a constellation: `origin`](#anchoring-a-constellation-origin).

**Example:**
```json
"leo-sats": [
  {
    "!constellation": {
      "distribution": "uniform-orbits",
      "orbits": [
        {
          "height": 550.0,
          "inclination": 53.0,
          "orbits-per-longitude": 24,
          "sats-per-orbit": 66
        }
      ]
    }
  }
]
```

---

## Anchoring a constellation: `origin`

`origin` is a **top-level** scenario key naming the point of the Earth the simulation is about. It is the zero of the orbital grid: with an `origin` set and no extra offsets, the first satellite of every orbital plane flies exactly over it at simulation time 0, and the rest of the constellation is laid out around it as usual.

Without `origin`, the first satellite of each plane starts at *(inclination° N, 0° E)*.

```json
{
  "name": "leo-origin-anchor",
  "origin": {
    "latitude": 41.9028,
    "longitude": -12.4964,
    "pass": "ascending"
  },
  "leo-sats": [ /* ... */ ]
}
```

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `latitude` | double | - | Latitude of the area of interest, in degrees, within `[-90, 90]`. |
| `longitude` | double | - | Longitude of the area of interest, in degrees. |
| `pass` | string | `"ascending"` | Whether the anchored satellite is climbing north (`"ascending"`) or heading south (`"descending"`) as it crosses the origin. |
| `activeRadius` | double | `3000e3` | Radius, in meters, of the active bubble centred on the origin. Only read on the top-level `origin`. `0` disables the bubble. See [Active bubble](#active-bubble-originactiveradius). |

#### Per-constellation and per-orbit `origin`

`origin` can be set at three levels. For each orbit block the innermost one wins:

1. inside the orbit block (an element of `orbits`, or `orbit` for the `one` distribution);
2. inside the `!constellation` block;
3. at the top level of the scenario.

Here the first constellation inherits the top-level origin and the second sets its own:

```json
"origin": { "latitude": 42.3601, "longitude": -71.0589 },
"leo-sats": [
  {
    // No origin of its own: anchored over Boston by the top-level key.
    "!constellation": {
      "distribution": "uniform-orbits",
      "orbits": [
        { "height": 550.0, "inclination": 53.0, "orbits-per-longitude": 6, "sats-per-orbit": 4 }
      ]
    }
  },
  {
    // Anchored over Rome instead, crossing it southbound.
    "!constellation": {
      "distribution": "uniform-orbits",
      "origin": { "latitude": 41.9028, "longitude": 12.4964, "pass": "descending" },
      "orbits": [
        { "height": 1200.0, "inclination": 87.9, "orbits-per-longitude": 4, "sats-per-orbit": 3 }
      ]
    }
  }
]
```

`analysis/leo-groundtrack.py` follows the same precedence. When the shells sit over different origins, it draws each origin's star in its shell's colour and appends the origin to that shell's legend entry. The elevation panel then plots each shell over its own origin.

**Edge cases** An orbit never goes past `|latitude| = inclination`. If the origin is outside that band (e.g. latitude 60° on a 45°-inclined orbit), the first satellite starts at the origin's longitude and at the highest latitude the orbit reaches, here 45°.

#### Active bubble (`origin.activeRadius`)

When the top-level `origin` is set, IoD_Sim treats a sphere of radius `activeRadius` centred on the origin, at ground level, as the area that matters. Every 100 ms of simulated time it checks each NR gNB that has a `GeocentricMobilityModel` (that is, every satellite gNB). A gNB is put to sleep when all of these hold:

- it is farther than `activeRadius` from the origin (straight-line distance, not along the ground);
- no UE context is open on it;
- no UE is camped on, or connecting to, any of its cells.

A sleeping gNB's PHY keeps its slot clock running, so its frame numbering stays aligned with the rest of the network. It does not run the MAC scheduler and transmits nothing, not even MIB or SIB. The node, its mobility, its ISLs and its other devices keep working normally. The satellites themselves are always created. A satellite that enters the bubble later wakes up within 100 ms and starts broadcasting again.

A sleeping gNB also wakes up immediately, without waiting for the next check, when:

- a UE context is created on it (e.g. a handover towards it);
- a UE's RRC moves to one of its cells (e.g. a UE attached to it with `closest` or `max-rsrp`).

In the 50-satellite benchmark (origin over Rome, Earth occlusion filter on in both runs) the bubble cut the run time from 83 s to 34 s. The application statistics and the UE RRC events stayed identical.

```json
"origin": { "latitude": 41.9028, "longitude": 12.4964, "activeRadius": 2500e3 }
```

**Choosing the radius** The bubble is measured from the origin on the ground, so `activeRadius` must exceed the slant range at which your satellites become useful. At 10° elevation that is about 1450 km for a 400 km orbit, 1800 km at 550 km and 3150 km at 1200 km, so the 3000 km default is too small for the highest shells. With a radius that is too small, a satellite the UEs could use stays asleep. Use `0` to switch the bubble off.

**Limitations**
- A UE far outside the bubble cannot discover a sleeping cell by itself through cell search, because that cell sends no MIB/SIB. Put the origin where your UEs are.
- Terrestrial gNBs (without a `GeocentricMobilityModel`) are never put to sleep.

---

## Dynamic IP Resolution (`@ip`)

When configuring applications (like `ns3::UdpClient` or `ns3::OnOffApplication`), you often need to specify the destination IP address (e.g. for the `Remote` attribute). Since IP addresses in IoD-Sim are dynamically assigned to nodes during the setup phase, you may not know the exact IP address of a destination node beforehand.

To solve this, IoD-Sim introduces the `@ip` dynamic resolution. Instead of hardcoding an IP string (e.g., `"10.0.0.1"`), you can pass an `@ip` object. The simulation engine will automatically resolve the IP address of the target device when initializing the configuration.

### Structure of an `@ip` object
An `@ip` block must contain a `key` representing the target group, and optionally an `index`, `device`, `v6`, and `addressIndex`.

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `key`     | string | - | The target group container (e.g., `"vehicles"`, `"leo-sats"`, `"nodes"`). |
| `index`   | uint32_t | `0` | The index of the node within the specified container group. |
| `device`  | uint32_t | `0` | The index of the specific network device (NetDevice) on the node to query the IP address from. |
| `v6`      | boolean | `false` | If true, resolves the IPv6 address of the device instead of the IPv4 address. |
| `addressIndex` | uint32_t | *auto* | The index of the IP address on the interface to select. If omitted, it automatically selects index 0 for IPv4 and index 1 for IPv6 (first likely is link local) (if available, otherwise 0). |

### Usage Example inside an Array (e.g. `AddressValue` for `Remote`)
For attributes like `Remote` that require an array combining the IP address and a Port (e.g. `["10.0.0.1", 1234]`), you can replace the string element with the `@ip` object:

```json
"applications": [
  {
    "name": "ns3::UdpClient",
    "attributes": [
      {
        "name": "Remote",
        "value": [
          {
            "@ip": {
              "key": "vehicles",
              "index": 1,
              "device": 0
            }
          },
          1234
        ]
      }
    ]
  }
]
```

or even simpler direcltly using the object without the array if the attribute accepts an `AddressValue` directly:

```json
"applications": [
  {
    "name": "ns3::UdpClient",
    "attributes": [
      {
        "name": "Remote",
        "value": {
          "@ip": {
            "key": "vehicles",
            "index": 1,
            "device": 0,
            "port": 1234
          }
        }
      }
    ]
  }
]
```

---

## Configuration Examples

### Example 1: Short simulation with 2 satellites and 1 car
```json
{
  "name": "leo-nr-short-test",
  "resultsPath": "../results/",
  "logOnFile": false,
  "duration": 10,
  "vehicles": [
    {
      "mobilityModel": {
        "name": "ns3::GeoConstantVelocityMobility",
        "attributes": [
          {"name": "InitialLatitude", "value": 45.0},
          {"name": "InitialLongitude", "value": 10.0},
          {"name": "Altitude", "value": 0.0},
          {"name": "Speed", "value": 20.0},
          {"name": "Azimuth", "value": 0.0}
        ]
      }
    }
  ],
  "leo-sats": [
    {
      "mobilityModel": {
        "name": "ns3::GeoLeoOrbitMobility",
        "attributes": [
          {"name": "Altitude", "value": 550.0},
          {"name": "Inclination", "value": 53.0},
          {"name": "Longitude", "value": 0.0},
          {"name": "Offset", "value": 0.0},
          {"name": "RetrogradeOrbit", "value": false}
        ]
      }
    },
    {
      "mobilityModel": {
        "name": "ns3::GeoLeoOrbitMobility",
        "attributes": [
          {"name": "Altitude", "value": 550.0},
          {"name": "Inclination", "value": 53.0},
          {"name": "Longitude", "value": 0.0},
          {"name": "Offset", "value": 180.0},
          {"name": "RetrogradeOrbit", "value": false}
        ]
      }
    }
  ]
}
```

---

## NR Radio Environment Map

It is possible to generate Radio Environment Maps (REM) for the NR scenarios to visualize the SINR coverage. To enable the generation you need to specify the `--radioMaps` flag in the command line of the scenario executable.
Additionally, you can specify the `--closeAfterRadioMaps` flag to automatically close the simulation right after all radio maps have been generated. This is useful when you only want to compute coverage without running the full simulation.

### `radioMaps`
**Type**: `array[object]`
**Description**: List of Radio Map configurations. It allows generating multiple maps for different PHY layers (lte or nr).

Each object in the list contains:
- `phyLayerId` (integer): ID of the PHY layer (usually 0).
- `bwpId` (integer or string): ID of the Bandwidth Part to analyze (only nr). You can also specify the string `"all"` to sequentially compute and aggregate a maximum-value radio map across all configured Bandwidth Parts.
- `txNodes` (array): List of nodes to be used as transmitters. Can contain strings ("gNB", "UE") or objects defining specific nodes.
- `rxNode` (object/string): The node to be used as receiver. Can be a string ("firstUE", "firstGNB") or an object defining a specific node.
- `parameters` (object): Key-value pairs matching the `NrRadioEnvironmentMapHelper` attributes.

#### Node Selection (`txNodes` and `rxNode`)

**`txNodes`**:
Can be a list of strings or objects.
- **Strings**:
    - `"gNB"`: Selects all gNBs configured in the simulation (default if empty).
    - `"UE"`: Selects all UEs.
- **Objects**:
    - `key` (string): The container key (e.g., "vehicles", "leo-sats", "gNBs").
    - `index` (integer): The index of the node in the container.
    - `deviceIndex` (integer, optional): The index of the specific NetDevice on the node (0, 1, ...). If not specified or -1, all compatible devices on the node are selected.

**`rxNode`**:
Can be a string or an object.
- **Strings**:
    - `"firstUE"`: Selects the first UE found (default).
    - `"firstGNB"`: Selects the first gNB found.
- **Objects**:
    - `key` (string): The container key.
    - `index` (integer): The index of the node.
    - `deviceIndex` (integer, optional): The specific device index. If not specified, the first compatible device on the node is selected.

**Common Parameters:**
- `XMin`, `XMax`, `YMin`, `YMax`: Coordinates of the map boundaries (in meters).
- `Z`: Altitude of the map plane (in meters).
- `XRes`, `YRes`: Resolution (number of points) along X and Y axes.

**Example:**
```json
"radioMaps": [
  {
    "phyLayerId": 0,
    "bwpId": 0,
    "parameters": {
      "XMin": "0",
      "XMax": "1000",
      "YMin": "0",
      "YMax": "1000",
      "Z": "1.5",
      "XRes": "50",
      "YRes": "50"
    }
  }
]
```

#### Geocentric Radio Map

For LEO satellite scenarios, it is often necessary to generate a global radio map using geocentric coordinates (latitude/longitude). This can be achieved by specifying the `coordinates` parameter and configuring the map boundaries in degrees.

**Additional Parameters:**
- `coordinates` (string): Set to `"geocentric"` to enable geocentric mode.
- `logGeocentricREM` (boolean): If `true`, the geocentric REM (ECEF coordinates) will be saved to a file.

**Geocentric Parameters:**
- `MinLon`, `MaxLon`: Longitude range in degrees.
- `MinLat`, `MaxLat`: Latitude range in degrees.
- `Altitude`: Altitude in meters from the earth surface.
- `XRes`, `YRes`: Resolution (number of points) along Longitude and Latitude.

**Example:**
```json
"radioMaps": [
  {
    "phyLayerId": 0,
    "bwpId": 0,
    "coordinates": "geocentric",
    "logGeocentricREM": true,
    "parameters": {
      "MinLon": "-180.0",
      "MaxLon": "180.0",
      "MinLat": "-90.0",
      "MaxLat": "90.0",
      "Altitude": "2.0",
      "XRes": "100",
      "YRes": "50",
      "RemMode": "CoverageArea",
    }
  }
]
```

#### Node Selection Examples

**1. Default behavior (All gNBs transmit, First UE receives)**
```json
"txNodes": "gNB",
"rxNode": "firstUE"
```

**2. Specific Nodes by Container Index**
Selects the first satellite as transmitter and the first vehicle as receiver.
```json
"txNodes": [
  {
    "key": "leo-sats",
    "index": 0
  }
],
"rxNode": {
  "key": "vehicles",
  "index": 0
}
```

**3. Specific Network Device by Index (`deviceIndex`)**
Selects a specific NetDevice (e.g., index 1) on the node.
```json
"rxNode": {
  "key": "vehicles",
  "index": 0,
  "deviceIndex": 1
}
```

---

## Output traces of LEO / NR runs

Besides the ns-3 and NR statistics, a run writes these CSV files in its results folder.

| File | Written when | Columns |
|------|--------------|---------|
| `leo-sat-trace.csv` | the scenario has `leo-sats` | `Time,Node,X,Y,Z,Latitude,Longitude,Altitude` |
| `vehicle-trace.csv` | the scenario has `vehicles` | `Time,Node,X,Y,Z,Latitude,Longitude,Altitude,NearestSatId,NearestSatElevationAngle` |
| `terrestrial-gnb-trace.csv` | a node that is not a satellite hosts an NR gNB | `Time,Node,KeyIndex,CellIds,X,Y,Z,Latitude,Longitude,Altitude` |
| `ground-stations.csv` | an NR layer has `islDelayMode` | `PhyLayer,GroundStation,Latitude,Longitude,Altitude,X,Y,Z` |
| `isl-delay-trace.csv` | `islDelayMode.updateLog` is `true` | `Time,GNbNodeId,Attached,NextHopPath,TotalDelay,GsCoords,SatX,SatY,SatZ` |
| `node-roles.csv` | always | `NodeId,KeyIndex,NetDevicesCount,NetDeviceTypes,IpAddresses,CellIds` |

`X, Y, Z` are geocentric (ECEF) metres, and `Latitude, Longitude, Altitude` geographic degrees and metres.

---

## Useful Tools and Scripts

The `IoD-Sim` repository includes several python scripts and tools to help you design, analyze, and benchmark your LEO-NR scenarios.

### 1. Visualization & Analysis
- **`analysis/leo-geo-view.py`**: A very useful tool for visualizing the geographic layout, orbits, and movements of your nodes (satellites and ground vehicles) using the scenario JSON configuration.
- **`analysis/plot-leo-nr-ue-stats.py`**: A plotting tool dedicated to parsing and visualizing UE (User Equipment) statistics from your NR-LEO simulations, making it easier to analyze throughput, latency, and packet loss.
- **`analysis/leo-groundtrack.py`**: Similar to leo-geo-view.py but the ground track of every satellite goes on an equirectangular world map, with a marker where each one starts and the origin itself. Below the map, a second panel shows the best elevation angle the constellation offers over the origin through the run. The script reads `leo-sat-trace.csv` and the `config.json` the run saved beside it.

### 2. Scenario Generation
- **`tools/generate-leo-congestion-scenario.py`**: Automatically generates LEO congestion example configurations. This script is handy for creating heavy-load scenarios to test the limits of your topology or the NR MAC schedulers.

### 3. Benchmarks
Inside the `tools/leo-benchmarks/` directory, you will find scripts used to benchmark the performance and execution time of the simulator under varying conditions.
> Before running the benchmarks, you must compile the simulator using the provided Docker container (in compile folder) to ensure a clean, reproducible, and optimized build environment.
- **`tools/leo-benchmarks/run_bench.py`**: Executes the benchmark suite.
- **`tools/leo-benchmarks/plot_benchmarks.py`**: Plots the results generated by the benchmark runs, providing visual comparisons of execution times or other metrics.