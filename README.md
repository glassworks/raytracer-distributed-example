# The example farm

A toy render farm in C++, to show how a controller shares out work among workers. The controller splits an image into squares and deals them out over TCP. Each worker waits a moment, as if it were rendering, then sends its square back. The controller puts the image back together and saves it in `runs/`.

Nothing is rendered. What it shows is the dealing, a protocol, and what happens when a worker goes away. The protocol is in [docs/rfc.md](docs/rfc.md).

## Try it

Open the project in its dev container (VS Code: *Dev Containers: Reopen in Container*), then in a terminal:

```sh
make run
```

That's a controller and four workers, in one program. About ten seconds later, the image is in `runs/<date>/image.png`, next to `report.json`, which says who did how many tiles.

`make build`, `make test` and `make clean` work as in the raytracer. The network code uses POSIX sockets, so on Windows, use the dev container or Docker.

## A controller and its workers

The controller, in a terminal:

```sh
make controller
```

It splits `images/example.png` into 300 squares and listens on port 24600, which no common program uses. Then a worker, in another terminal:

```sh
make worker CONTROLLER=localhost:24600 GROUP=rayban LOGIN=alice
```

Start as many workers as you like, before or after the controller. A worker waits for its controller, and when the render is over, it waits for the next one. Ctrl-C stops it.

| Variable | Default | What it is |
|---|---|---|
| `SCENE` | `images/example.png` | The image to split: any PNG. Given anything else, such as a raytracer's scene, the controller splits `images/example.png` |
| `PORT` | `24600` | The controller's port |
| `TILES` | `300` | About how many squares |
| `MIN_WAIT`, `MAX_WAIT` | `1000`, `3000` | How long a worker waits for each square, in milliseconds: at random, between the two |
| `CONTROLLER` | `localhost:24600` | The controller's address, for a worker |
| `GROUP`, `LOGIN` | None | The worker's group and its student's GitHub login. Both are required |

For example: `make controller SCENE=my-render.png TILES=50 MIN_WAIT=200 MAX_WAIT=500`.

A controller in the dev container can only be reached from your own machine. For workers on other machines, start it with Docker.

## With Docker, without the dev container

Build the image once, from the project's folder:

```sh
docker build -t farm-example .devcontainer
```

The controller, which workers on other machines can reach on port 24600:

```sh
docker run --rm -it -v "$PWD":/workspaces/example -w /workspaces/example -p 24600:24600 farm-example make controller
```

A worker, for a controller on the same machine:

```sh
docker run --rm -it -v "$PWD":/workspaces/example -w /workspaces/example farm-example make worker CONTROLLER=host.docker.internal:24600 GROUP=rayban LOGIN=alice
```

- A worker on another machine uses the controller machine's address, such as `CONTROLLER=192.168.1.20:24600`.
- The project is mounted where the dev container has it, `/workspaces/example`, so that both can share `build/`.

## How it works

```text
src/
  main.cpp                 the three modes: controller, worker, and demo for make run
  controller/controller.*  deals out the tiles, with a thread for each worker
  farm/task_queue.*        the tiles still to do, shared by those threads
  farm/tiles.*             splits the image into squares
  worker/worker.*          connects, waits as each task says, sends the tile back
  protocol/messages.*      HELLO, TASK and RESULT: writing and reading them
  net/connection.*         TCP connections whose reads give up at a deadline
  image/image.*            the image in memory, read and written as PNG with LodePNG
  console/console.*        the progress bar
tests/                     make test
```

Three ideas carry it:

- **A thread for each worker.** In the controller, each connected worker has a thread that loops: take a tile from the queue, send it, wait for its result. See `Controller::work` and `Controller::deal`.
- **A shared queue.** When a worker goes away, its tile goes back to the front of the queue, and the next worker that's free takes it. See `TaskQueue::giveBack`.
- **Reads with a deadline.** A worker that goes silent can't hold the controller up: after its wait plus 10 seconds, its tile goes to someone else.
