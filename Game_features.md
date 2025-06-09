# Caltech Sunday Soccer League - Feature Guide

## Core Gameplay Features

### Team Selection
- Players can choose from 3 different teams (BEAVER BALLERS, COSMICS FC, TED LASSO FC)
- Each team has unique player sprites and characteristics
- Player 1 selects first, followed by Player 2
- Press SPACE to continue after both teams are selected

### Player Movement
- Player 1 uses WASD keys for movement
- Player 2 uses Arrow keys for movement
- Only the player closest to the ball on each team is controllable
- Active players are automatically selected based on proximity to the ball

### Ball Mechanics
- Ball can be possessed by players within a certain radius
- Players can pass, shoot, or dribble with the ball
- Ball velocity changes based on kick type (pass or shot)
- Ball automatically stays with the player who possesses it
- Fast-moving balls cannot be caught directly

### Passing System
- Player 1: Press Z to pass to nearest teammate
- Player 2: Press M to pass to nearest teammate
- Pass targeting automatically finds closest teammate in range
- Pass completion logic ensures ball arrives at target player

### Shooting System
- Player 1: Press X to shoot with high velocity
- Player 2: Press N to shoot with high velocity
- Shot direction is based on player movement or team direction

### Player Substitutions
- Player 1: Press Q to substitute a random player
- Player 2: Press B to substitute a random player
- New player enters from the sideline with fresh graphics

### Match Flow
- Line-up at start of match shows both teams before kickoff
- Press Enter to start the game after lineup
- Timer counts up throughout the match
- Game transitions to penalties if tied at end of regulation

### Game Events
- Goal detection with celebration animations
- Corner kicks when ball crosses end line (last touched by defending team)
- Goal kicks when ball crosses end line (last touched by attacking team)
- Free kicks occur when player with the ball is intercepted when they are not moving (foul)

### Referee
- Referee follows play based on ball possession
- Whistle sounds for free kicks

### Penalty Shootout
- Activates after a tied game
- Teams take turns shooting
- Winner determined by best of 3 kicks, then sudden death
- Special penalty mechanics with success probability

### User Interface
- Scoreboard shows current score and time
- Team names displayed during gameplay
- Goal celebrations show scoring team
- Game over screen displays final result and winner

### Sound Effects
- Crowd noise during gameplay
- Kick sounds when ball is passed or shot
- Referee whistle for free kicks

