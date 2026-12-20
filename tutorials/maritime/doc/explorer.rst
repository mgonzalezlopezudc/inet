Interactive Maritime Physics Explorer
=====================================

Use these live in-browser calculators to build intuition for INET's underwater
acoustic, optical, and routing/ranging models before editing ``omnetpp.ini``.
Each calculator isolates part of a model. Check the assumptions in its
panel before applying the result to a simulation.

- **Acoustic Link Budget:** ``AcousticPathLoss.cc`` (Thorp absorption +
  geometric spreading) and ``AcousticBackgroundNoise.cc`` (Stojanovic/Wenz
  ambient noise integrated in 10 Hz bins across 1–50 kHz).
- **Underwater Optical Link Budget:** ``OpticalPathLoss.cc`` (3D beam-cone
  solid angle, projected aperture ratio, near-field check, and Beer-Lambert
  extinction).
- **DBR Holding Time & Mobile AUV Ranging:** ``UnderwaterForwarder.cc``
  (``computeDbrHold``) and ``RuntimeRangePositionEstimator`` sequential
  ranging drift.
- **LEO VDE-SAT Pass & DTN Contacts:** Circular-orbit slant range, one-way RF
  delay, overhead pass duration, revisit gap, and the submission limit for
  ``BundleUdpCla``. Compare the gap with ``maxRecordAge``.
- **MAC Contention & Airtime:** Frame airtime, propagation-to-airtime ratio,
  ALOHA collision probability, Slotted FAMA slot sizing, and T-Lohi orthogonal
  pilot-bank sizing.
- **Ocean SSP, Current Drift & Doppler:** Linear thermocline and Munk SOFAR
  sound speeds (``AcousticSspPropagation``), depth-stratified Ekman current
  (``OceanCurrentMobility``), and radial-velocity Doppler shift & SNR penalty
  (``AcousticPathLoss``).

.. raw:: html

   <style>
     .mpe-wrap {
       font-family: inherit;
       margin: 1.5rem 0;
     }
     .mpe-tabs {
       display: flex;
       flex-wrap: wrap;
       gap: 0.5rem;
       margin-bottom: 1rem;
     }
     .mpe-tab {
       padding: 0.5rem 1rem;
       border: 1px solid rgba(128, 128, 128, 0.35);
       border-radius: 6px;
       background: rgba(128, 128, 128, 0.08);
       color: inherit;
       cursor: pointer;
       font-weight: 600;
       font-size: 0.92rem;
       transition: background 0.15s, border-color 0.15s;
     }
     .mpe-tab:hover {
       background: rgba(20, 91, 145, 0.14);
     }
     .mpe-tab.active {
       background: #145b91;
       color: #ffffff;
       border-color: #145b91;
     }
     .mpe-panel {
       display: none;
       border: 1px solid rgba(128, 128, 128, 0.3);
       border-radius: 8px;
       padding: 1.25rem;
       background: rgba(128, 128, 128, 0.04);
     }
     .mpe-panel.active {
       display: block;
     }
     .mpe-grid {
       display: grid;
       grid-template-columns: repeat(auto-fit, minmax(220px, 1fr));
       gap: 0.9rem 1.25rem;
       margin-bottom: 1.25rem;
     }
     .mpe-control label {
       display: flex;
       justify-content: space-between;
       font-size: 0.86rem;
       font-weight: 600;
       margin-bottom: 0.25rem;
     }
     .mpe-control input[type="range"] {
       width: 100%;
       accent-color: #145b91;
     }
     .mpe-val {
       font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
       color: #145b91;
     }
     .mpe-results {
       display: grid;
       grid-template-columns: repeat(auto-fit, minmax(165px, 1fr));
       gap: 0.75rem;
       padding-top: 1rem;
       border-top: 1px solid rgba(128, 128, 128, 0.25);
     }
     .mpe-card {
       padding: 0.75rem 0.9rem;
       border-radius: 6px;
       border: 1px solid rgba(128, 128, 128, 0.25);
       background: rgba(128, 128, 128, 0.06);
     }
     .mpe-card-label {
       font-size: 0.78rem;
       opacity: 0.82;
       margin-bottom: 0.25rem;
     }
     .mpe-card-value {
       font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
       font-size: 1.1rem;
       font-weight: 700;
     }
     .mpe-badge-ok { color: #007669; }
     .mpe-badge-warn { color: #d98218; }
     .mpe-badge-bad { color: #c84b31; }
     .mpe-note {
       margin-top: 0.85rem;
       font-size: 0.84rem;
       opacity: 0.85;
     }
     .mpe-ini-box {
       margin-top: 1.1rem;
       border: 1px solid rgba(128, 128, 128, 0.3);
       border-radius: 8px;
       overflow: hidden;
       background: rgba(128, 128, 128, 0.05);
     }
     .mpe-ini-head {
       display: flex;
       justify-content: space-between;
       align-items: center;
       padding: 0.5rem 0.9rem;
       border-bottom: 1px solid rgba(128, 128, 128, 0.25);
       font-size: 0.84rem;
       font-weight: 600;
     }
     .mpe-copy-btn {
       padding: 0.28rem 0.7rem;
       border: 1px solid rgba(20, 91, 145, 0.5);
       border-radius: 5px;
       background: rgba(20, 91, 145, 0.12);
       color: inherit;
       cursor: pointer;
       font-size: 0.8rem;
       font-weight: 600;
     }
     .mpe-copy-btn:hover {
       background: #145b91;
       color: #ffffff;
     }
     .mpe-ini-pre {
       margin: 0;
       padding: 0.85rem 1rem;
       font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
       font-size: 0.82rem;
       line-height: 1.45;
       overflow-x: auto;
       white-space: pre;
     }
   </style>

   <div class="mpe-wrap" id="maritime-physics-explorer">
     <div class="mpe-tabs" role="tablist">
       <button class="mpe-tab active" data-tab="acoustic" type="button">1. Acoustic Link Budget</button>
       <button class="mpe-tab" data-tab="optical" type="button">2. Underwater Optical Budget</button>
       <button class="mpe-tab" data-tab="dbr" type="button">3. DBR Holding Time &amp; AUV Ranging</button>
       <button class="mpe-tab" data-tab="vdesat" type="button">4. LEO VDE-SAT Pass &amp; DTN Contacts</button>
       <button class="mpe-tab" data-tab="mac" type="button">5. MAC Contention &amp; Airtime</button>
       <button class="mpe-tab" data-tab="ocean" type="button">6. Ocean SSP, Current &amp; Doppler</button>
     </div>

     <!-- Panel 1: Acoustic Link Budget -->
     <div class="mpe-panel active" id="mpe-panel-acoustic">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label>Center frequency <span class="mpe-val" id="ac-freq-val">12.0 kHz</span></label>
           <input type="range" id="ac-freq" min="2" max="45" step="0.5" value="12">
         </div>
         <div class="mpe-control">
           <label>Distance <span class="mpe-val" id="ac-dist-val">1000 m</span></label>
           <input type="range" id="ac-dist" min="10" max="10000" step="10" value="1000">
         </div>
         <div class="mpe-control">
           <label>Spreading factor (k) <span class="mpe-val" id="ac-k-val">1.50</span></label>
           <input type="range" id="ac-k" min="1.0" max="2.0" step="0.05" value="1.5">
         </div>
         <div class="mpe-control">
           <label>TX power <span class="mpe-val" id="ac-ptx-val">10.0 W</span></label>
           <input type="range" id="ac-ptx" min="0.5" max="100" step="0.5" value="10">
         </div>
         <div class="mpe-control">
           <label>Bandwidth <span class="mpe-val" id="ac-bw-val">4000 Hz</span></label>
           <input type="range" id="ac-bw" min="500" max="8000" step="100" value="4000">
         </div>
         <div class="mpe-control">
           <label>Shipping activity (s) <span class="mpe-val" id="ac-ship-val">0.50</span></label>
           <input type="range" id="ac-ship" min="0" max="1" step="0.05" value="0.5">
         </div>
         <div class="mpe-control">
           <label>Wind speed <span class="mpe-val" id="ac-wind-val">5.0 m/s</span></label>
           <input type="range" id="ac-wind" min="0" max="15" step="0.5" value="5">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Thorp absorption</div>
           <div class="mpe-card-value" id="ac-out-alpha">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Transmission loss</div>
           <div class="mpe-card-value" id="ac-out-tl">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Received power</div>
           <div class="mpe-card-value" id="ac-out-prx">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Wenz band noise</div>
           <div class="mpe-card-value" id="ac-out-noise">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Received SNR</div>
           <div class="mpe-card-value" id="ac-out-snr">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Propagation delay (1500 m/s)</div>
           <div class="mpe-card-value" id="ac-out-delay">—</div>
         </div>
       </div>
       <div class="mpe-note">
         Matches <code>AcousticPathLoss::computeTransmissionLoss</code> (with <code>referenceDistance = 1 m</code>) and
         <code>AcousticBackgroundNoise</code> (10 Hz bin integration across <code>[f - B/2, f + B/2]</code>).
       </div>
     </div>

     <!-- Panel 2: Underwater Optical Budget -->
     <div class="mpe-panel" id="mpe-panel-optical">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label>Range <span class="mpe-val" id="op-dist-val">10.0 m</span></label>
           <input type="range" id="op-dist" min="2" max="60" step="0.5" value="10">
         </div>
         <div class="mpe-control">
           <label>Extinction coeff (c) <span class="mpe-val" id="op-ext-val">0.10 /m</span></label>
           <input type="range" id="op-ext" min="0.05" max="1.50" step="0.01" value="0.10">
         </div>
         <div class="mpe-control">
           <label>Beam half-angle <span class="mpe-val" id="op-beam-val">20 deg</span></label>
           <input type="range" id="op-beam" min="5" max="60" step="1" value="20">
         </div>
         <div class="mpe-control">
           <label>Aperture area <span class="mpe-val" id="op-ap-val">0.010 m²</span></label>
           <input type="range" id="op-ap" min="0.001" max="0.050" step="0.001" value="0.010">
         </div>
         <div class="mpe-control">
           <label>Emitted power <span class="mpe-val" id="op-ptx-val">1.0 W</span></label>
           <input type="range" id="op-ptx" min="0.1" max="10.0" step="0.1" value="1.0">
         </div>
         <div class="mpe-control">
           <label>Rx sensitivity <span class="mpe-val" id="op-sens-val">10 uW</span></label>
           <input type="range" id="op-sens" min="1" max="100" step="1" value="10">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Beer-Lambert factor</div>
           <div class="mpe-card-value" id="op-out-bl">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Total link gain</div>
           <div class="mpe-card-value" id="op-out-gain">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Received power</div>
           <div class="mpe-card-value" id="op-out-prx">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Margin vs sensitivity</div>
           <div class="mpe-card-value" id="op-out-margin">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Link status</div>
           <div class="mpe-card-value" id="op-out-status">—</div>
         </div>
       </div>
       <div class="mpe-note">
         Matches <code>OpticalPathLoss::Geometry::computeGain</code> for boresight-aligned transceivers
         (<code>minimumDistance = 5 m</code>, far-field criterion <code>apertureRadius / distance &le; 0.01</code>).
         The defaults match Tutorial Step 3. For Lab 1, keep the 10 m range and
         compare extinction coefficients of 0.32 and 0.34 per metre against
         the 10 µW sensitivity. The snippet records range in a comment.
         Node positions and headings in the simulation determine the actual link geometry.
       </div>
     </div>

     <!-- Panel 3: DBR Holding Time & Mobile AUV Ranging -->
     <div class="mpe-panel" id="mpe-panel-dbr">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label>DBR range (R) <span class="mpe-val" id="dbr-r-val">300 m</span></label>
           <input type="range" id="dbr-r" min="50" max="1000" step="10" value="300">
         </div>
         <div class="mpe-control">
           <label>Depth progress (Δd) <span class="mpe-val" id="dbr-prog-val">150 m</span></label>
           <input type="range" id="dbr-prog" min="0" max="300" step="5" value="150">
         </div>
         <div class="mpe-control">
           <label>DBR delta (δ) <span class="mpe-val" id="dbr-delta-val">50 m</span></label>
           <input type="range" id="dbr-delta" min="10" max="200" step="5" value="50">
         </div>
         <div class="mpe-control">
           <label>Sound speed (c) <span class="mpe-val" id="dbr-c-val">1500 m/s</span></label>
           <input type="range" id="dbr-c" min="1450" max="1550" step="5" value="1500">
         </div>
         <div class="mpe-control">
           <label>AUV speed (v) <span class="mpe-val" id="auv-v-val">2.0 m/s</span></label>
           <input type="range" id="auv-v" min="0" max="5" step="0.1" value="2.0">
         </div>
         <div class="mpe-control">
           <label>Sequential round span (ΔT) <span class="mpe-val" id="auv-dt-val">4.0 s</span></label>
           <input type="range" id="auv-dt" min="0.5" max="15" step="0.5" value="4.0">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">DBR holding time</div>
           <div class="mpe-card-value" id="dbr-out-hold">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Suppression window (R / c)</div>
           <div class="mpe-card-value" id="dbr-out-prop">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">AUV travel during round</div>
           <div class="mpe-card-value" id="auv-out-travel">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Uncompensated midpoint drift</div>
           <div class="mpe-card-value" id="auv-out-drift">—</div>
         </div>
       </div>
       <div class="mpe-note">
         DBR holding time uses <code>2 * R * (R - Δd) / (c * δ)</code> from
         <code>UnderwaterForwarder::computeDbrHold</code>. Higher depth progress yields a shorter hold timer so
         shallower relays forward first and suppress deeper copies.
       </div>
     </div>

     <!-- Panel 4: LEO VDE-SAT Pass & DTN Contacts -->
     <div class="mpe-panel" id="mpe-panel-vdesat">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label>Orbital altitude (h) <span class="mpe-val" id="sat-alt-val">600 km</span></label>
           <input type="range" id="sat-alt" min="400" max="1200" step="25" value="600">
         </div>
         <div class="mpe-control">
           <label>Min elevation angle <span class="mpe-val" id="sat-el-val">10 deg</span></label>
           <input type="range" id="sat-el" min="5" max="45" step="1" value="10">
         </div>
         <div class="mpe-control">
           <label>Satellites in plane <span class="mpe-val" id="sat-n-val">4</span></label>
           <input type="range" id="sat-n" min="1" max="16" step="1" value="4">
         </div>
         <div class="mpe-control">
           <label>DTN pacingSeconds <span class="mpe-val" id="sat-pace-val">0.5 s</span></label>
           <input type="range" id="sat-pace" min="0.1" max="2.0" step="0.1" value="0.5">
         </div>
         <div class="mpe-control">
           <label>Sink maxRecordAge <span class="mpe-val" id="sat-age-val">900 s</span></label>
           <input type="range" id="sat-age" min="60" max="3600" step="60" value="900">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Horizon slant range</div>
           <div class="mpe-card-value" id="sat-out-slant">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">One-way RF delay (zenith–horizon)</div>
           <div class="mpe-card-value" id="sat-out-delay">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Overhead pass duration</div>
           <div class="mpe-card-value" id="sat-out-pass">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">In-plane revisit gap</div>
           <div class="mpe-card-value" id="sat-out-gap">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Submission limit per contact</div>
           <div class="mpe-card-value" id="sat-out-cap">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Age budget after the gap</div>
           <div class="mpe-card-value" id="sat-out-fresh">—</div>
         </div>
       </div>
       <div class="mpe-note">
         The orbit model estimates the gap between overhead passes. The exported
         contact uses the pass duration rounded to whole seconds. A queued bundle
         can leave at opening, then every <code>pacingSeconds</code> until just
         before closure. The limit assumes no earlier pacing constraint.
         For a record created at closure, the gap alone consumes part or all
         of <code>maxRecordAge</code>. Queueing and delivery take additional time.
         The sink rejects records at or beyond the age limit.
       </div>
     </div>

     <!-- Panel 5: MAC Contention & Airtime -->
     <div class="mpe-panel" id="mpe-panel-mac">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label>Competing nodes (N) <span class="mpe-val" id="mac-n-val">5</span></label>
           <input type="range" id="mac-n" min="2" max="16" step="1" value="5">
         </div>
         <div class="mpe-control">
           <label>Frame size (L) <span class="mpe-val" id="mac-len-val">100 B</span></label>
           <input type="range" id="mac-len" min="32" max="512" step="8" value="100">
         </div>
         <div class="mpe-control">
           <label>Bitrate (R) <span class="mpe-val" id="mac-rate-val">10 kbps</span></label>
           <input type="range" id="mac-rate" min="1" max="30" step="1" value="10">
         </div>
         <div class="mpe-control">
           <label>Max link range (D) <span class="mpe-val" id="mac-dist-val">150 m</span></label>
           <input type="range" id="mac-dist" min="50" max="3000" step="50" value="150">
         </div>
         <div class="mpe-control">
           <label>Guard time (t_g) <span class="mpe-val" id="mac-guard-val">250 ms</span></label>
           <input type="range" id="mac-guard" min="50" max="500" step="25" value="250">
         </div>
         <div class="mpe-control">
           <label>Rate per node (λ) <span class="mpe-val" id="mac-lam-val">0.15 pkt/s</span></label>
           <input type="range" id="mac-lam" min="0.02" max="0.50" step="0.02" value="0.15">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Frame airtime (T_tx)</div>
           <div class="mpe-card-value" id="mac-out-tx">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Max propagation (τ_max)</div>
           <div class="mpe-card-value" id="mac-out-prop">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Pure ALOHA collision prob.</div>
           <div class="mpe-card-value" id="mac-out-aloha">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Slotted FAMA min slot</div>
           <div class="mpe-card-value" id="mac-out-fama">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">T-Lohi pilot bank</div>
           <div class="mpe-card-value" id="mac-out-pilots">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">T-Lohi contention round</div>
           <div class="mpe-card-value" id="mac-out-cr">—</div>
         </div>
       </div>
       <div class="mpe-note">
         Compares unscheduled ALOHA (<code>1 - exp(-2 N λ T_tx)</code>), Slotted FAMA slot sizing
         (<code>τ_max + T_tx + t_g</code>), and T-Lohi orthogonal pilot-bank contention rounds
         (<code>AcousticToneAccessInterface</code>, see the 3-source contention study in the Maritime Capstone showcase).
       </div>
     </div>

     <!-- Panel 6: Ocean SSP, Current Drift & Doppler -->
     <div class="mpe-panel" id="mpe-panel-ocean">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label>Operating depth (d) <span class="mpe-val" id="oc-depth-val">200 m</span></label>
           <input type="range" id="oc-depth" min="0" max="3000" step="25" value="200">
         </div>
         <div class="mpe-control">
           <label>Thermocline gradient <span class="mpe-val" id="oc-grad-val">-0.08 /s</span></label>
           <input type="range" id="oc-grad" min="-0.20" max="0.05" step="0.01" value="-0.08">
         </div>
         <div class="mpe-control">
           <label>Surface current (u₀) <span class="mpe-val" id="oc-curr-val">0.50 m/s</span></label>
           <input type="range" id="oc-curr" min="0" max="2.0" step="0.05" value="0.50">
         </div>
         <div class="mpe-control">
           <label>Current decay depth <span class="mpe-val" id="oc-decay-val">50 m</span></label>
           <input type="range" id="oc-decay" min="10" max="200" step="10" value="50">
         </div>
         <div class="mpe-control">
           <label>Radial AUV speed (v_r) <span class="mpe-val" id="oc-vrad-val">2.5 m/s</span></label>
           <input type="range" id="oc-vrad" min="0" max="6.0" step="0.1" value="2.5">
         </div>
         <div class="mpe-control">
           <label>Carrier frequency (f_c) <span class="mpe-val" id="oc-fc-val">12.0 kHz</span></label>
           <input type="range" id="oc-fc" min="2" max="40" step="0.5" value="12">
         </div>
         <div class="mpe-control">
           <label>Coherence BW (B_coh) <span class="mpe-val" id="oc-bcoh-val">20 Hz</span></label>
           <input type="range" id="oc-bcoh" min="5" max="100" step="5" value="20">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Linear SSP c(d)</div>
           <div class="mpe-card-value" id="oc-out-lin">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Munk SOFAR c(d)</div>
           <div class="mpe-card-value" id="oc-out-munk">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Ekman current u(d)</div>
           <div class="mpe-card-value" id="oc-out-curr">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Acoustic Doppler shift</div>
           <div class="mpe-card-value" id="oc-out-df">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Doppler SNR penalty</div>
           <div class="mpe-card-value" id="oc-out-pen">—</div>
         </div>
       </div>
       <div class="mpe-note">
         Matches <code>AcousticSspPropagation</code> (linear/Munk), <code>OceanCurrentMobility</code>
         (<code>u₀ exp(-d / D_decay)</code>), and <code>AcousticPathLoss</code> opt-in Lorentzian Doppler penalty
         (<code>1 / (1 + (Δf / B_coh)²)</code>).
       </div>
     </div>

     <!-- Live omnetpp.ini snippet generator -->
     <div class="mpe-ini-box">
       <div class="mpe-ini-head">
         <span id="mpe-ini-title">Generated omnetpp.ini snippet (Acoustic Link Budget)</span>
         <button class="mpe-copy-btn" id="mpe-copy-btn" type="button">Copy snippet</button>
       </div>
       <pre class="mpe-ini-pre" id="mpe-ini-code"></pre>
     </div>
   </div>

   <script>
   (function() {
     const root = document.getElementById("maritime-physics-explorer");
     if (!root) return;

     let activeTab = "acoustic";
     const snippets = { acoustic: "", optical: "", dbr: "", vdesat: "", mac: "", ocean: "" };
     const titles = {
       acoustic: "Generated omnetpp.ini snippet (Acoustic Link Budget)",
       optical: "Generated omnetpp.ini snippet (Underwater Optical Budget)",
       dbr: "Generated omnetpp.ini snippet (DBR Holding Time & Mobile AUV Ranging)",
       vdesat: "Generated omnetpp.ini snippet (LEO VDE-SAT Pass & DTN Contacts)",
       mac: "Generated omnetpp.ini snippet (T-Lohi Orthogonal-Pilot Reservation MAC)",
       ocean: "Generated omnetpp.ini snippet (Ocean SSP, Current Drift & Doppler)"
     };

     function renderSnippet() {
       const titleEl = document.getElementById("mpe-ini-title");
       const codeEl = document.getElementById("mpe-ini-code");
       if (titleEl) titleEl.textContent = titles[activeTab] || "Generated omnetpp.ini snippet";
       if (codeEl) codeEl.textContent = snippets[activeTab] || "";
     }

     const copyBtn = document.getElementById("mpe-copy-btn");
     if (copyBtn) {
       copyBtn.addEventListener("click", () => {
         const text = snippets[activeTab] || "";
         if (navigator.clipboard && navigator.clipboard.writeText) {
           navigator.clipboard.writeText(text).then(() => {
             copyBtn.textContent = "Copied!";
             setTimeout(() => { copyBtn.textContent = "Copy snippet"; }, 1400);
           }).catch(() => {});
         }
       });
     }

     root.querySelectorAll(".mpe-tab").forEach(btn => {
       btn.addEventListener("click", () => {
         root.querySelectorAll(".mpe-tab").forEach(b => b.classList.remove("active"));
         root.querySelectorAll(".mpe-panel").forEach(p => p.classList.remove("active"));
         btn.classList.add("active");
         activeTab = btn.dataset.tab;
         const panel = document.getElementById("mpe-panel-" + activeTab);
         if (panel) panel.classList.add("active");
         renderSnippet();
       });
     });

     const $ = id => document.getElementById(id);

     // 1. Acoustic calculator (AcousticPathLoss.cc + AcousticBackgroundNoise.cc)
     const REF_POWER = 1e-12 / (1025 * 1500);
     function wenzPsd(fKHz, shipping, wind) {
       const logF = Math.log10(fKHz);
       const turb = 17 - 30 * logF;
       const ship = 40 + 20 * (shipping - 0.5) + 26 * logF - 60 * Math.log10(fKHz + 0.03);
       const waves = 50 + 7.5 * Math.sqrt(wind) + 20 * logF - 40 * Math.log10(fKHz + 0.4);
       const therm = -15 + 20 * logF;
       return REF_POWER * (Math.pow(10, turb / 10) + Math.pow(10, ship / 10)
         + Math.pow(10, waves / 10) + Math.pow(10, therm / 10));
     }

     function updateAcoustic() {
       const fKHz = parseFloat($("ac-freq").value);
       const dist = parseFloat($("ac-dist").value);
       const k = parseFloat($("ac-k").value);
       const ptxW = parseFloat($("ac-ptx").value);
       const bw = parseFloat($("ac-bw").value);
       const ship = parseFloat($("ac-ship").value);
       const wind = parseFloat($("ac-wind").value);

       $("ac-freq-val").textContent = fKHz.toFixed(1) + " kHz";
       $("ac-dist-val").textContent = dist.toFixed(0) + " m";
       $("ac-k-val").textContent = k.toFixed(2);
       $("ac-ptx-val").textContent = ptxW.toFixed(1) + " W";
       $("ac-bw-val").textContent = bw.toFixed(0) + " Hz";
       $("ac-ship-val").textContent = ship.toFixed(2);
       $("ac-wind-val").textContent = wind.toFixed(1) + " m/s";

       const f2 = fKHz * fKHz;
       const alphaKm = 0.11 / (1 + 1 / f2) + 44 / (1 + 4100 / f2) + 0.000275 * f2 + 0.003;
       const tlDb = (dist <= 1) ? 0 : (10 * k * Math.log10(dist) + (alphaKm / 1000) * (dist - 1));
       const ptxDbm = 10 * Math.log10(ptxW * 1000);
       const prxDbm = ptxDbm - tlDb;

       const lowerHz = Math.max(1000, fKHz * 1000 - bw / 2);
       const upperHz = Math.min(50000, fKHz * 1000 + bw / 2);
       let noiseW = 0;
       for (let hz = lowerHz; hz < upperHz; hz += 10) {
         const binW = Math.min(10, upperHz - hz);
         noiseW += wenzPsd((hz + binW / 2) / 1000, ship, wind) * binW;
       }
       const noiseDbm = 10 * Math.log10(Math.max(noiseW, 1e-30) * 1000);
       const snrDb = prxDbm - noiseDbm;
       const delayMs = (dist / 1500) * 1000;

       $("ac-out-alpha").textContent = alphaKm.toFixed(3) + " dB/km";
       $("ac-out-tl").textContent = tlDb.toFixed(1) + " dB";
       $("ac-out-prx").textContent = prxDbm.toFixed(1) + " dBm";
       $("ac-out-noise").textContent = noiseDbm.toFixed(1) + " dBm";
       const snrEl = $("ac-out-snr");
       snrEl.textContent = snrDb.toFixed(1) + " dB";
       snrEl.className = "mpe-card-value " + (snrDb >= 10 ? "mpe-badge-ok" : (snrDb >= 0 ? "mpe-badge-warn" : "mpe-badge-bad"));
       $("ac-out-delay").textContent = delayMs >= 1000 ? (delayMs / 1000).toFixed(2) + " s" : delayMs.toFixed(1) + " ms";

       snippets.acoustic = [
         "# Analytical underwater acoustic link (AcousticPathLoss + AcousticBackgroundNoise)",
         "*.acousticMedium.pathLoss.typename = \"AcousticPathLoss\"",
         "*.acousticMedium.pathLoss.spreadingFactor = " + k.toFixed(2),
         "*.acousticMedium.backgroundNoise.typename = \"AcousticBackgroundNoise\"",
         "*.acousticMedium.backgroundNoise.shippingActivity = " + ship.toFixed(2),
         "*.acousticMedium.backgroundNoise.windSpeed = " + wind.toFixed(1) + "mps",
         "**.wlan[0].radio.transmitter.analogModel.power = " + ptxW.toFixed(1) + "W",
         "**.wlan[0].radio.transmitter.analogModel.centerFrequency = " + fKHz.toFixed(1) + "kHz",
         "**.wlan[0].radio.transmitter.analogModel.bandwidth = " + bw.toFixed(0) + "Hz",
         "# At d = " + dist.toFixed(0) + " m: TL = " + tlDb.toFixed(1) + " dB, Prx = " + prxDbm.toFixed(1) + " dBm, SNR = " + snrDb.toFixed(1) + " dB"
       ].join("\n");
       if (activeTab === "acoustic") renderSnippet();
     }

     // 2. Optical calculator (OpticalPathLoss.cc)
     function updateOptical() {
       const dist = parseFloat($("op-dist").value);
       const ext = parseFloat($("op-ext").value);
       const beamDeg = parseFloat($("op-beam").value);
       const apArea = parseFloat($("op-ap").value);
       const ptxW = parseFloat($("op-ptx").value);
       const sensUw = parseFloat($("op-sens").value);

       $("op-dist-val").textContent = dist.toFixed(1) + " m";
       $("op-ext-val").textContent = ext.toFixed(2) + " /m";
       $("op-beam-val").textContent = beamDeg.toFixed(0) + " deg";
       $("op-ap-val").textContent = apArea.toFixed(3) + " m²";
       $("op-ptx-val").textContent = ptxW.toFixed(1) + " W";
       $("op-sens-val").textContent = sensUw.toFixed(0) + " uW";

       const beamRad = beamDeg * Math.PI / 180;
       const chord = 2 * Math.sin(beamRad / 2);
       const chordSq = chord * chord;
       const apRadius = Math.sqrt(apArea / Math.PI);
       const apRatio = apRadius / dist;
       const nearField = (dist < 5.0) || (apRatio > 0.01);
       const bl = Math.exp(-ext * dist);
       const projRatio = apRatio / Math.sqrt(chordSq);
       const gain = nearField ? 0 : Math.min(projRatio * projRatio, 1.0) * bl;
       const prxUw = ptxW * gain * 1e6;
       const marginDb = (prxUw > 0) ? 10 * Math.log10(prxUw / sensUw) : -Infinity;

       $("op-out-bl").textContent = bl.toExponential(2);
       $("op-out-gain").textContent = gain > 0 ? (10 * Math.log10(gain)).toFixed(1) + " dB" : "0 (N/A)";
       $("op-out-prx").textContent = nearField ? "0 uW" : (prxUw >= 1000 ? (prxUw / 1000).toFixed(2) + " mW" : prxUw.toFixed(2) + " uW");
       $("op-out-margin").textContent = Number.isFinite(marginDb) ? (marginDb >= 0 ? "+" : "") + marginDb.toFixed(1) + " dB" : "—";

       const stEl = $("op-out-status");
       if (nearField) {
         stEl.textContent = "NEAR_FIELD";
         stEl.className = "mpe-card-value mpe-badge-warn";
       } else if (prxUw >= sensUw) {
         stEl.textContent = "IN_DOMAIN (OK)";
         stEl.className = "mpe-card-value mpe-badge-ok";
       } else {
         stEl.textContent = "BELOW_SENS";
         stEl.className = "mpe-card-value mpe-badge-bad";
       }

       snippets.optical = [
         "# Underwater blue-green optical link (OpticalInterface + OpticalPathLoss)",
         "*.opticalMedium.pathLoss.beamHalfAngle = " + beamDeg.toFixed(0) + "deg",
         "*.opticalMedium.pathLoss.fieldOfViewHalfAngle = " + beamDeg.toFixed(0) + "deg",
         "*.opticalMedium.pathLoss.apertureArea = " + apArea.toFixed(3) + "m2",
         "*.opticalMedium.pathLoss.extinctionCoefficient = " + ext.toFixed(2) + "per_m",
         "*.opticalMedium.pathLoss.minimumDistance = 5m",
         "**.wlan[0].typename = \"OpticalInterface\"",
         "**.wlan[0].emittedPower = " + ptxW.toFixed(1) + "W",
         "**.wlan[0].sensitivity = " + sensUw.toFixed(0) + "uW",
         "# At d = " + dist.toFixed(1) + " m: status = " + stEl.textContent + ", Prx = " + $("op-out-prx").textContent
       ].join("\n");
       if (activeTab === "optical") renderSnippet();
     }

     // 3. DBR & Mobile AUV ranging
     function updateDbr() {
       const r = parseFloat($("dbr-r").value);
       const progInput = $("dbr-prog");
       progInput.max = String(r);
       let prog = parseFloat(progInput.value);
       if (prog > r) { prog = r; progInput.value = String(r); }
       const delta = parseFloat($("dbr-delta").value);
       const c = parseFloat($("dbr-c").value);
       const v = parseFloat($("auv-v").value);
       const dt = parseFloat($("auv-dt").value);

       $("dbr-r-val").textContent = r.toFixed(0) + " m";
       $("dbr-prog-val").textContent = prog.toFixed(0) + " m";
       $("dbr-delta-val").textContent = delta.toFixed(0) + " m";
       $("dbr-c-val").textContent = c.toFixed(0) + " m/s";
       $("auv-v-val").textContent = v.toFixed(1) + " m/s";
       $("auv-dt-val").textContent = dt.toFixed(1) + " s";

       const holdSec = (2 * r * (r - prog)) / (c * delta);
       const propMs = (r / c) * 1000;
       const travel = v * dt;
       const midpointDrift = 0.5 * travel;

       $("dbr-out-hold").textContent = holdSec >= 1 ? holdSec.toFixed(3) + " s" : (holdSec * 1000).toFixed(1) + " ms";
       $("dbr-out-prop").textContent = propMs.toFixed(1) + " ms";
       $("auv-out-travel").textContent = travel.toFixed(2) + " m";
       const driftEl = $("auv-out-drift");
       driftEl.textContent = "±" + midpointDrift.toFixed(2) + " m";
       driftEl.className = "mpe-card-value " + (midpointDrift <= 1.0 ? "mpe-badge-ok" : (midpointDrift <= 5.0 ? "mpe-badge-warn" : "mpe-badge-bad"));

       snippets.dbr = [
         "# U8 UnderwaterDbr forwarding & mobile AUV ranging parameters",
         "**.app[0].typename = \"UnderwaterDbr\"",
         "**.app[0].dbrRangeMm = " + Math.round(r * 1000),
         "**.app[0].dbrDeltaMm = " + Math.round(delta * 1000),
         "**.app[0].dbrSoundSpeed = " + c.toFixed(0) + "mps",
         "*.auv.mobility.speed = " + v.toFixed(1) + "mps",
         "# For Δd = " + prog.toFixed(0) + " m: hold = " + $("dbr-out-hold").textContent + ", uncompensated drift = " + driftEl.textContent
       ].join("\n");
       if (activeTab === "dbr") renderSnippet();
     }

     // 4. LEO VDE-SAT Pass & DTN Contacts
     function submissionLimit(duration, pacing) {
       // The pacing slider advances in tenths of a second. Count whole ticks.
       return Math.ceil(Math.round(duration * 10) / Math.round(pacing * 10));
     }

     function updateVdeSat() {
       const h = parseFloat($("sat-alt").value);
       const elDeg = parseFloat($("sat-el").value);
       const nSat = parseFloat($("sat-n").value);
       const pace = parseFloat($("sat-pace").value);
       const maxAge = parseFloat($("sat-age").value);

       $("sat-alt-val").textContent = h.toFixed(0) + " km";
       $("sat-el-val").textContent = elDeg.toFixed(0) + " deg";
       $("sat-n-val").textContent = nSat.toFixed(0);
       $("sat-pace-val").textContent = pace.toFixed(1) + " s";
       $("sat-age-val").textContent = maxAge.toFixed(0) + " s";

       const RE = 6371.0;
       const MU = 398600.4418;
       const C = 299792.458;
       const r = RE + h;
       const el = elDeg * Math.PI / 180;
       const periodSec = 2 * Math.PI * Math.sqrt(Math.pow(r, 3) / MU);
       const lambda = Math.acos((RE / r) * Math.cos(el)) - el;
       const slantMax = Math.sqrt(r * r - Math.pow(RE * Math.cos(el), 2)) - RE * Math.sin(el);
       const passSec = periodSec * (lambda / Math.PI);
       const gapSec = Math.max(0, (periodSec / nSat) - passSec);
       const dMinMs = (h / C) * 1000;
       const dMaxMs = (slantMax / C) * 1000;
       const contactSec = Math.round(passSec);
       const maxBundles = submissionLimit(contactSec, pace);

       $("sat-out-slant").textContent = slantMax.toFixed(0) + " km";
       $("sat-out-delay").textContent = dMinMs.toFixed(1) + "–" + dMaxMs.toFixed(1) + " ms";
       $("sat-out-pass").textContent = (passSec / 60).toFixed(1) + " min (" + passSec.toFixed(0) + " s)";
       $("sat-out-gap").textContent = (gapSec / 60).toFixed(1) + " min (" + gapSec.toFixed(0) + " s)";
       $("sat-out-cap").textContent = maxBundles.toLocaleString() + " submissions";
       const freshEl = $("sat-out-fresh");
       const remaining = maxAge - gapSec;
       freshEl.textContent = remaining > 0 ? remaining.toFixed(2) + " s left" : "Expired by next pass";
       freshEl.className = "mpe-card-value " + (remaining > 0 ? "mpe-badge-ok" : "mpe-badge-bad");

       snippets.vdesat = [
         "# BPv7 DTN contact pacing & freshness sized for LEO pass geometry",
         "*.buoy.app[1].typename = \"BundleUdpCla\"",
         "*.buoy.app[1].pacingSeconds = \"" + pace.toFixed(1) + "\"",
         "*.buoy.app[1].contacts = \"0 10.0 " + (10 + contactSec).toFixed(1) + "\"",
         "*.shore.app[1].typename = \"MarineDtnObservationSink\"",
         "*.shore.app[1].maxRecordAge = " + maxAge.toFixed(0) + "s",
         "# h = " + h.toFixed(0) + " km, el >= " + elDeg.toFixed(0) + " deg: contact " + contactSec + " s (" + maxBundles + " submissions max), gap ~ " + gapSec.toFixed(0) + " s"
       ].join("\n");
       if (activeTab === "vdesat") renderSnippet();
     }

     // 5. MAC Contention & Airtime
     function updateMac() {
       const n = parseInt($("mac-n").value, 10);
       const lenB = parseFloat($("mac-len").value);
       const rateKbps = parseFloat($("mac-rate").value);
       const distM = parseFloat($("mac-dist").value);
       const guardMs = parseFloat($("mac-guard").value);
       const lam = parseFloat($("mac-lam").value);

       $("mac-n-val").textContent = String(n);
       $("mac-len-val").textContent = lenB.toFixed(0) + " B";
       $("mac-rate-val").textContent = rateKbps.toFixed(0) + " kbps";
       $("mac-dist-val").textContent = distM.toFixed(0) + " m";
       $("mac-guard-val").textContent = guardMs.toFixed(0) + " ms";
       $("mac-lam-val").textContent = lam.toFixed(2) + " pkt/s";

       const txMs = (lenB * 8) / rateKbps;
       const propMs = (distM / 1500.0) * 1000.0;
       const G = n * lam * (txMs / 1000.0);
       const pColl = 1.0 - Math.exp(-2.0 * G);
       const famaSlotMs = propMs + txMs + guardMs;
       const crMs = propMs + guardMs;
       const spacingHz = 400;
       const totalPilotBwHz = n * spacingHz;
       const slotSec = Math.max(0.5, Math.ceil((famaSlotMs / 1000.0) * 4) / 4);

       $("mac-out-tx").textContent = txMs.toFixed(1) + " ms";
       $("mac-out-prop").textContent = propMs >= 1000 ? (propMs / 1000).toFixed(2) + " s" : propMs.toFixed(1) + " ms";
       const alohaEl = $("mac-out-aloha");
       alohaEl.textContent = (pColl * 100).toFixed(1) + "%";
       alohaEl.className = "mpe-card-value " + (pColl < 0.15 ? "mpe-badge-ok" : (pColl < 0.4 ? "mpe-badge-warn" : "mpe-badge-bad"));
       $("mac-out-fama").textContent = famaSlotMs >= 1000 ? (famaSlotMs / 1000).toFixed(2) + " s" : famaSlotMs.toFixed(0) + " ms";
       $("mac-out-pilots").textContent = n + " pilots (" + (totalPilotBwHz / 1000).toFixed(1) + " kHz)";
       $("mac-out-cr").textContent = crMs >= 1000 ? (crMs / 1000).toFixed(2) + " s" : crMs.toFixed(0) + " ms";

       snippets.mac = [
         "# T-Lohi orthogonal-pilot reservation MAC sized for N = " + n + " nodes",
         "**.wlan[0].typename = \"AcousticToneAccessInterface\"",
         "**.wlan[0].bitrate = " + Math.round(rateKbps * 1000) + "bps",
         "**.wlan[0].mac.mtu = " + Math.round(lenB + 20) + "B",
         "**.wlan[0].mac.slotDuration = " + slotSec.toFixed(2) + "s",
         "**.wlan[0].mac.guard = " + Math.round(guardMs) + "ms",
         "**.wlan[0].tone.pilotCount = " + n,
         "**.wlan[0].tone.pilotBaseFrequency = 10000Hz",
         "**.wlan[0].tone.pilotSpacing = " + spacingHz + "Hz",
         "**.wlan[0].tone.pilotBandwidth = 200Hz",
         "# Pure ALOHA P_coll = " + (pColl * 100).toFixed(1) + "%, FAMA min slot = " + famaSlotMs.toFixed(0) + " ms"
       ].join("\n");
       if (activeTab === "mac") renderSnippet();
     }

     // 6. Ocean SSP, Current Drift & Doppler
     function updateOcean() {
       const d = parseFloat($("oc-depth").value);
       const grad = parseFloat($("oc-grad").value);
       const u0 = parseFloat($("oc-curr").value);
       const decayD = parseFloat($("oc-decay").value);
       const vrad = parseFloat($("oc-vrad").value);
       const fcKHz = parseFloat($("oc-fc").value);
       const bCoh = parseFloat($("oc-bcoh").value);

       $("oc-depth-val").textContent = d.toFixed(0) + " m";
       $("oc-grad-val").textContent = grad.toFixed(2) + " /s";
       $("oc-curr-val").textContent = u0.toFixed(2) + " m/s";
       $("oc-decay-val").textContent = decayD.toFixed(0) + " m";
       $("oc-vrad-val").textContent = vrad.toFixed(1) + " m/s";
       $("oc-fc-val").textContent = fcKHz.toFixed(1) + " kHz";
       $("oc-bcoh-val").textContent = bCoh.toFixed(0) + " Hz";

       const cLin = Math.max(1400.0, 1520.0 + grad * d);
       const zTilde = 2.0 * (d - 1300.0) / 1300.0;
       const cMunk = Math.max(1400.0, 1492.0 * (1.0 + 0.00737 * (zTilde + Math.exp(-zTilde) - 1.0)));
       const uDepth = u0 * Math.exp(-d / decayD);
       const dfHz = (fcKHz * 1000.0) * vrad / cLin;
       const gain = 1.0 / (1.0 + Math.pow(dfHz / bCoh, 2));
       const penDb = -10.0 * Math.log10(gain);

       $("oc-out-lin").textContent = cLin.toFixed(1) + " m/s";
       $("oc-out-munk").textContent = cMunk.toFixed(1) + " m/s";
       $("oc-out-curr").textContent = uDepth.toFixed(3) + " m/s";
       $("oc-out-df").textContent = dfHz.toFixed(1) + " Hz";
       const penEl = $("oc-out-pen");
       penEl.textContent = "-" + penDb.toFixed(2) + " dB";
       penEl.className = "mpe-card-value " + (penDb < 1.0 ? "mpe-badge-ok" : (penDb <= 3.5 ? "mpe-badge-warn" : "mpe-badge-bad"));

       snippets.ocean = [
         "# Depth-dependent SSP, Ekman ocean current drift, and opt-in Doppler SNR penalty",
         "*.acousticMedium.propagation.typename = \"AcousticSspPropagation\"",
         "*.acousticMedium.propagation.profile = \"linear\"",
         "*.acousticMedium.propagation.propagationSpeed = 1520mps",
         "*.acousticMedium.propagation.soundSpeedGradient = " + grad.toFixed(2),
         "*.acousticMedium.pathLoss.enableDopplerPenalty = true",
         "*.acousticMedium.pathLoss.dopplerCoherenceBandwidth = " + bCoh.toFixed(0) + "Hz",
         "*.auv.mobility.typename = \"OceanCurrentMobility\"",
         "*.auv.mobility.surfaceCurrentX = " + u0.toFixed(2) + "mps",
         "*.auv.mobility.currentDecayDepth = " + decayD.toFixed(0) + "m",
         "# At d = " + d.toFixed(0) + " m: c_lin = " + cLin.toFixed(1) + " m/s, u(d) = " + uDepth.toFixed(3) + " m/s, Δf = " + dfHz.toFixed(1) + " Hz (-" + penDb.toFixed(2) + " dB)"
       ].join("\n");
       if (activeTab === "ocean") renderSnippet();
     }

     ["ac-freq", "ac-dist", "ac-k", "ac-ptx", "ac-bw", "ac-ship", "ac-wind"].forEach(id => {
       $(id).addEventListener("input", updateAcoustic);
     });
     ["op-dist", "op-ext", "op-beam", "op-ap", "op-ptx", "op-sens"].forEach(id => {
       $(id).addEventListener("input", updateOptical);
     });
     ["dbr-r", "dbr-prog", "dbr-delta", "dbr-c", "auv-v", "auv-dt"].forEach(id => {
       $(id).addEventListener("input", updateDbr);
     });
     ["sat-alt", "sat-el", "sat-n", "sat-pace", "sat-age"].forEach(id => {
       $(id).addEventListener("input", updateVdeSat);
     });
     ["mac-n", "mac-len", "mac-rate", "mac-dist", "mac-guard", "mac-lam"].forEach(id => {
       $(id).addEventListener("input", updateMac);
     });
     ["oc-depth", "oc-grad", "oc-curr", "oc-decay", "oc-vrad", "oc-fc", "oc-bcoh"].forEach(id => {
       $(id).addEventListener("input", updateOcean);
     });

     updateAcoustic();
     updateOptical();
     updateDbr();
     updateVdeSat();
     updateMac();
     updateOcean();
   })();
   </script>

Related Guides
--------------

- :doc:`Maritime Seabed-to-Shore Tutorial <index>` — apply these link budgets
  and timers directly in Steps 1–5.
- :doc:`Maritime Learning Map, Model Decision Matrix & Glossary <learning-map>` —
  choose the right MAC, routing, channel, and backhaul models for your scenario.
