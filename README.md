# Caltech Sunday Soccer League – Game Design Document

---

## Team Members

- **Alexander Abakah**
- **Brendan Lee**
- **Prince Mutegetsi**

---

## Game Concept

A simulation of the *Caltech Sunday Soccer League. T*his is a 2-player soccer game to mimic the usual Sunday game. To make a bit realistic, we have added some physics simulations. Players select teams, control their squad with keyboard inputs, and compete to score the most goals before time runs out. If tied, team go on penalties knockout until a winner is declared. 

---

## Core Features & Development Priorities

### Priority 1: Setup the Game World

| Feature | Assigned To | Week |
| --- | --- | --- |
| Create green soccer field with lines | Alexander | Week 1 |
| Add realistic goal posts | Brendan | Week 1 |
| Add soccer ball in center | Brendan | Week 1 |
| Add 12 players (6 per team) can use images if possible | Prince | Week 1 |
| Enable random players movement | Prince | Week 1 |

---

### Priority 2: Game Mechanics & Control

| Feature | Assigned To | Week |
| --- | --- | --- |
| Game time management | Alexander | Week 1–2 |
| Player controls (Arrow keys and A, Z, X, S keys), fault detection. | Prince | Week 2 |
| Shooting mechanics (long press), free kicks, corner kicks, goal kicks. | Alexander | Week 2 |
| Goal detection & scorekeeping | Brendan | Week 2 |

---

### Priority 3: Gameplay Dynamics

| Feature | Assigned To | Week |
| --- | --- | --- |
| Add referee, add way to stop game on referee whistle. | Brendan | Week 2 |
| Ball out-of-bounds + respawn logic for a new ball, throw ball | Brendan | Week 2 |
| Automated movement strategy | Alexander | Week 2 |
| Choosing team and Colors | Prince | Week 2 |

---

### Priority 4: Polish & Expansion

| Feature | Assigned To | Week |
| --- | --- | --- |
| Substitute players & player line-up animations | Prince | Week 3 |
| Add audio effects (crowd, goal, whistle) | Brendan | Week 3 |
| Penalty shootout logic | Alexander | Week 3 |

---

## User Flow

1. **Team Selection Screen** – Player 1 and Player 2 choose teams and team colors.
2. **Kickoff** – Players are placed on the field and the game timer starts.
3. **Match Play** – Players control 6-player teams (with one active player at a time).
4. **Win Condition** – The team with the highest score when the timer ends wins.
5. **Tie Condition** – If the game is tied, it enters a penalty shootout round.
6. **Final Screen** – Winner is announced; scores displayed.

---

## Time & Score Display

- **Timer** displayed top-left, below the scores.
- **Team Scores** shown at top-left of the screen.

---

## Controls

- **Player 1:** Arrow keys (Left, Right, Up, Down) for movement
- **Player 2:** Keys (A,Z,S,X) for movement
- We also have keys for tackle, defending(W,E for one player) and (O,P) for the other.
- **Shooting:** Long press in any direction triggers a shot
- **Players auto-switch when ball possession changes (future feature)**

---

## Physics & Movement

- Ball uses velocity with friction.
- Shooting is direction-sensitive.
- Random idle movement for non-active players.
- Autonomous movement of teammates to follow ball direction when out of possession.

---

## Disaster Recovery Plan

| Team Member | Contingency Plan |
| --- | --- |
| **Alexander** | Simplify autonomous movement logic and prioritize core shooting physics. Dedicate weekends for catch-up. |
| **Brendan** | Implement basic bounding box collisions first. Shift sound design to Alexander or Prince if needed. |
| **Prince** | Focus on basic player movement first. Delay animation logic until core features are done. Shift tasks as needed during team meetings. |

Team meets every two days to rebalance tasks.

---

## Game Assets

- **Field:** Custom drawn image or a field image
- **Players:** Colored circles or basic 2d circle like objects
- **Ball:** Circle with black and white colors with physics
- **Audio:** (crowd noise, kicks, goals, whistle)
