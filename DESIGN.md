# CC1101 gate remote: design

## Model
- **Gate:** the motorised gate being worked. It is closed, opening, open, closing or stopped part way. It can `Open()`, `Close()` and `Stop()`, each when it receives that button's code from one of its remotes. It sends nothing back, so a remote can't tell its state.
- **Remote:** works one gate by radio, on 433.92 MHz, from within its range. It has four buttons: open, close, stop and lock. A gate can have several remotes: the handheld is one, and this project's board is to be another.
- **Button:** one command to the gate. It belongs to a remote and has one code. `Press()` sends it. What the lock button does to the gate is unknown.
- **Code:** what the gate recognizes a button by. It is secret.

## Tests
- Pending mark: none; the project has no executable tests.
- The prose spec is the Model above.
