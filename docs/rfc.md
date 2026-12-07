# The example farm's protocol

| | |
|---|---|
| Status | Example |
| Version | 1 |

This is a toy RFC, for a toy farm. It moves squares of an image, not the tasks of a raytracer, and it isn't the class's RFC. It shows what an RFC pins down, and one simple way to share out work.

The key words MUST, MUST NOT, SHOULD and MAY are used as in [RFC 2119](https://www.rfc-editor.org/rfc/rfc2119).

## Summary

A controller splits an image into squares and deals them out to workers, one at a time. A worker waits as long as its task says, as if it were rendering, then sends the square back unchanged. The controller puts the image back together and saves it. A square whose worker goes away, or goes silent, is given to another worker.

## Terms

- **Controller:** the program that has the image, deals out the work and keeps the result.
- **Worker:** a program that does the work it's given. There may be any number, and they come and go.
- **Tile:** a square of the image, the unit of work. Its **id** is its number.
- **Task:** a tile sent to a worker, with how long to wait.
- **Result:** a tile's pixels, sent back by the worker.

## 1. Connection

1. Workers connect to the controller over TCP. The controller listens on a port given when it starts, 24600 by default, on every network interface.
2. A worker is started with the controller's address, its group's name and its student's login. It MUST connect to that address, and to nothing else.
3. A worker that can't connect, or whose connection closes, MUST wait a second, then try again, for as long as it runs. That's how it waits for the next controller. The pause matters: a worker that tries again at once can open thousands of connections a second.
4. A worker's first message MUST be `HELLO`. A controller MUST close a connection that hasn't said `HELLO` within 10 seconds.
5. The controller MUST NOT tell workers apart by their network address: only by their `HELLO`.

## 2. Messages

Each message is one line of ASCII text, ending with a line feed (`\n`), its words separated by a space. A line MUST NOT be longer than 1024 bytes.

| Message | From | Line | Followed by |
|---|---|---|---|
| `HELLO` | Worker | `HELLO <group> <login>` | Nothing |
| `TASK` | Controller | `TASK <id> <x> <y> <width> <height> <wait-ms> <bytes>` | The tile's pixels |
| `RESULT` | Worker | `RESULT <id> <bytes>` | The tile's pixels |

- `<group>` and `<login>` are 1 to 39 letters, digits, `-`, `_` or `.`.
- Numbers are whole numbers, 0 or more, in decimal.
- `<x>` and `<y>` are the tile's top-left corner in the image, in pixels, from the image's top left.
- Pixels are 3 bytes each, red, green and blue, row by row from the tile's top left: `<bytes>` is `<width>` × `<height>` × 3. Exactly that many bytes follow the line.

## 3. Tasks and results

1. The controller splits the image into squares of side round(√(width × height ÷ tiles)), where `tiles` is how many it was asked for. It numbers them from 0, left to right, then top to bottom. The last column and row MAY be narrower.
2. The controller pushes the work: it sends a worker a task as soon as it says `HELLO`, and the next as soon as its result arrives. A worker has one task at a time.
3. The controller chooses each task's wait at random, between a minimum and a maximum it was given.
4. A worker MUST wait `<wait-ms>` milliseconds, then send `RESULT` with the task's id and its pixels, unchanged.

## 4. Failures

1. If a worker's connection closes, its task waits again, first in line, for the next worker that's free.
2. If a worker's result hasn't arrived within the task's wait plus 10 seconds, the controller MUST close its connection and do the same with its task. The worker then reconnects, as in 1.3.
3. A result for another task, of another size, or whose pixels aren't the tile's, counts as no result: as in 4.2.
4. A tile counts once: the first good result for it is kept.

## 5. The end of a render

1. When every tile is in, the controller saves the image and a report in `runs/<date and time>/`, and closes every connection. Workers wait for the next controller, as in 1.3.
2. The image is `image.png`. The report is `report.json`:

```json
{
  "source": "images/example.png",
  "image": "image.png",
  "width": 800,
  "height": 600,
  "tiles": 300,
  "seconds": 41.2,
  "reassigned": 1,
  "workers": [
    {"group": "rayban", "login": "alice", "tiles": 151, "lost": 1},
    {"group": "rayban", "login": "bob", "tiles": 149, "lost": 0}
  ]
}
```

`reassigned` counts the tasks given to another worker, and each worker's `lost`, those it lost.

## Example

Alice's worker connects, and gets two tiles. `→` is from the worker, `←` from the controller.

```text
→ HELLO rayban alice
← TASK 0 0 0 40 40 1530 4800
← (4800 bytes: tile 0's pixels)
  (the worker waits 1530 ms)
→ RESULT 0 4800
→ (4800 bytes: the same pixels)
← TASK 7 280 0 40 40 2210 4800
← (4800 bytes)
```

The lines can be read with `nc`, as the controller sees them: `nc localhost 24600`, then type `HELLO test me`.

## Rationale

- **Text lines, then raw bytes.** The lines can be read and typed by hand. The pixels go as they are, with no encoding to cost time or lose precision, and the byte count says where they end.
- **One task at a time, pushed.** The simplest dealing there is, and a slow worker holds only one tile. The cost: a worker is idle while its result travels and its next task comes back. Sending two tasks ahead would hide that.
- **A timeout, not a heartbeat.** A worker sends nothing while it works, so silence alone can't tell a slow worker from a lost one. But the controller knows how long each task should take, so it gives each one its wait and then 10 seconds. A real raytracer doesn't know how long a tile will take: the class's RFC has to answer that differently.
- **Closing the connection of a silent worker.** A late result can then never arrive, so a tile can't be done twice by accident. The cost: a worker that was only slow loses its work, and reconnects.
- **What this RFC leaves out**, and the class's must answer: the scene and how it reaches workers, the rendering rules, a version for the protocol, how a result is checked against a reference, and the report's format.
