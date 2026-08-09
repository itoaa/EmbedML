# EmbedML — referensarkitektur för DC-chopper-styrning

Mål: en **industriellt sund** elektronisk styrning (fartreglage / DC-chopper) där  
reglering, skydd, sensing och datainsamling är tydligt skilda — och där ML  
**aldrig** är enda skyddslinjen.

Detta är produktkärnan. Webb-UI och logg är satelliter.

---

## 1. Designprinciper

1. **Determinism först** — skydd och gränser ska vara enkla att argumentera för (FMEA).
2. **Separation of concerns** — control ≠ protect ≠ log ≠ ML.
3. **Sense → Decide → Act** varje kontrolltick; logg kör långsammare.
4. **Degrade, inte bluff** — saknad/opålitlig sensor → lägre effekt eller stopp, aldrig “full prestanda på gissning” utan policy.
5. **Hybrid soft sensor** — fysik/observer som baseline; ML som residual (senare).
6. **Domän (OOD)** — utanför tränad/validerad range: lita inte på ML; sänk gränser.
7. **Samma schema labb → fordon** — logg v1 följer verkliga styrsignaler.

---

## 2. Lager

```
┌─────────────────────────────────────────────────────────┐
│  Supervisor (modes: NORMAL / DEGRADED / FAULT / STOP)   │
└────────────┬──────────────────────────────┬─────────────┘
             │                              │
     ┌───────▼───────┐              ┌───────▼───────┐
     │   Protect     │◄─────────────│    Sense      │
     │ OCP UV OT …   │  residual    │ validate I V T│
     └───────┬───────┘              └───────┬───────┘
             │                              │
             │                      ┌───────▼───────┐
             │                      │ Soft sensor   │
             │                      │ (fysik + ML*) │
             │                      └───────────────┘
     ┌───────▼───────┐
     │  Control loop │  setpoint → slew → (speed) → current PI → duty
     └───────┬───────┘
             │
     ┌───────▼───────┐
     │  Actuators    │  PWM duty, enable, dir   (platform)
     └───────────────┘

     ┌───────────────┐
     │  Smart log    │  10–100 Hz / events   (common/)
     └───────────────┘
```

\* ML-block är pluggbart; default = fysikalisk skattning.

---

## 3. Timing (mål, justeras per MCU)

| Loop | Period | Innehåll |
|------|--------|----------|
| **Fast protect** | ≤ 100 µs–1 ms | Överström, hård gräns duty |
| **Control** | 1–5 kHz (början: 1 kHz) | PI ström, slew, speed outer (valfritt) |
| **Thermal / slow** | 10–50 Hz | Temp-derating, soft residual |
| **Log** | 100 Hz eval, smart emit | Schema v1 JSONL |

Blue Pill (M3): starta med **1 kHz control + protect i samma tick**.  
M4/M55: splitta later om mätningar kräver det.

---

## 4. Drifttillstånd (supervisor)

| State | Betydelse | Max effekt (policy-exempel) |
|-------|-----------|------------------------------|
| `INIT` | Uppstart, sensor self-check | 0 |
| `NORMAL` | Alla kritiska givare OK | 100 % av konfigurerat max |
| `DEGRADED` | Soft sensor / termik / OOD | t.ex. 50–70 % |
| `FAULT` | Skydd löst, latched | 0 (eller limp enligt policy) |
| `SAFE_STOP` | Medvetet stopp / disable | 0 |

Övergångar styrs av **protect + sense health**, inte av UI.

---

## 5. Sensing-karta

| Storhet | Källa | Roll |
|---------|--------|------|
| `i_out` | Shunt/Hall | Primär strömreglering + OCP |
| `v_in` | Divider | UVLO, effekt, soft sensor |
| `v_out` | Valfri | Last/effekt |
| `i_in` | Valfri | Plausibilitet / effektbalans |
| `duty` | Styrenhet | Aktuator-feedback |
| `rpm` | Encoder/back-EMF | Yttre loop / scenarios |
| `setpoint` | Pedal/kommando | Förarkommando 0–1 |
| `t_mosfet` | T1 | Derating, förluster |
| `t_inductor` | T2 | Långsam termik |
| `t_ambient` | T3 (senare) | Coverage / prediktion |
| `i_out_hat` | Soft sensor | Backup + residual |

### Plausibilitet (exempel)

- Stuck: ingen variation trots duty-ändring  
- Range: utanför fysiska gränser  
- Residual: `|i_out - i_out_hat|` stor under tid T  
- Rate: omöjlig di/dt  

---

## 6. Soft sensor (policy)

**Tillåtet:**

- Skatta `i_out` när mätning failar **och** state ∈ {NORMAL→DEGRADED}  
- Köra residual-övervakning när mätning fungerar  

**Otillåtet utan extra SIL-arbete:**

- Soft sensor som enda OCP vid full last  
- ML som sätter duty utan PI/skydd  

**Default-implementation i firmware:**  
effektbalans / modell:  
`i_out_hat ≈ (v_in * i_in_eff - P_loss(duty, i, T)) / max(v_out, ε)`  
eller enklare labb-placeholder:  
`i_out_hat = k * duty * v_in` (kalibreras).  

ML (Edge Impulse m.m.) byter in via `esc_soft_sensor` API senare.

**OOD:** om temp/V utanför konfigurerad domän → DEGRADED, `use_soft = false` om policy säger så.

---

## 7. Reglerstruktur (DC-chopper v1)

```
setpoint_cmd (0..1)
    → slew rate limit
    → i_ref = setpoint * i_max_eff   (i_max_eff från protect/thermal)
    → PI(i_ref, i_meas_or_hat) → duty_cmd
    → duty clamp [0, duty_max_eff]
    → PWM
```

Valfritt senare:

```
rpm_ref → PI_speed → i_ref → PI_current → duty
```

---

## 8. Skydd (prioritet)

1. **OCP** hård — instant duty↓ / disable  
2. **UVLO** — undervoltage  
3. **OT MOSFET / induktor** — derating kurva sedan fault  
4. **Sensor fail** — DEGRADED eller FAULT  
5. **OOD** — DEGRADED  
6. **Watchdog / timeout** kommando  

Varje skydd sätter flagga som loggas (`fault`, `limit_active`).

---

## 9. Kodkarta (repo)

```
firmware/control/
  esc_types.h         — delade enums/structs
  esc_config.h        — gränser, gains (kalibrerbara)
  esc_sense.c/h       — validering, residual
  esc_soft_sensor.c/h — skattning (fysik nu, ML senare)
  esc_protect.c/h     — skyddslogik
  esc_loop.c/h        — slew + PI
  esc_supervisor.c/h  — state machine + step()
firmware/port/
  esc_platform.h      — + esc_pwm_set_duty()
firmware/common/
  esc_runtime.c/h     — kallar supervisor @ 1 kHz, log @ 100 Hz
```

Board implementerar: sensorläsning, PWM, tid.

---

## 10. Verifiering (definition of done per nivå)

| Nivå | Kriterium |
|------|-----------|
| L0 | Supervisor stegar i demo utan motor (duty följer setpoint mjukt) |
| L1 | OCP/UV/OT simuleras via injicerade sense-värden → rätt state |
| L2 | Labblaster: strömreglering stabil, logg fångar transienter |
| L3 | Soft sensor residual + fail-injection → DEGRADED |
| L4 | Fordon: batteri, ambient T3, coverage-hörn |

---

## 11. Vad som medvetet *inte* ingår i v1-kärnan

- Full fältorienterad motorstyrning (FOC) — annan produktklass  
- Moln-only beslut  
- UI som styr skyddsgränser utan autentisering  

---

## 12. Nästa implementationssteg (efter denna scaffold)

1. Koppla `esc_runtime` till Blue Pill TIM PWM + ADC  
2. Kalibrera `esc_config` mot din shunt och maxström  
3. Hårdvarutest L0–L2  
4. Träna ML-residual när ni har data  
