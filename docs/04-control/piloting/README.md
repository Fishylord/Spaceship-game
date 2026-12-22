# Piloting

Hands-on control: what the player presses, how ships answer, and what they see. The physics is in [flight](../../02-simulation/flight/); these documents cover only the player's side.

| Document | Covers |
| --- | --- |
| [input-and-bindings](input-and-bindings.md) | Devices, schemes, contexts, default bindings, mouse models, curves |
| [flying-fighters](flying-fighters.md) | Throttle, boost, drift, targeting, power, squadron orders, landing, atmosphere |
| [flying-capital-ships](flying-capital-ships.md) | Helm orders, broadside and rolling helpers, weapon groups, damage control |
| [camera](camera.md) | Camera modes, scale transitions, picking, comfort |

Path of one input: device → action (bindings file) → command → intent → [flight computer](../../02-simulation/flight/flight-computer.md) → engines. AI, scripts and Claude join at "command", so anything a hand can do they can do.
