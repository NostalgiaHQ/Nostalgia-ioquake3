// Starts the built server as Nostalgia Server does, with its input and output as pipes, types into it and waits for it to
// stop by itself. It needs none of id's files: a game folder of its own holds an empty default.cfg.
//   node .github/pipe-check.mjs build/Release/ioq3ded
import { spawn } from "node:child_process";
import { mkdirSync, mkdtempSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";

const home = mkdtempSync(join(tmpdir(), "pipe-check-"));
mkdirSync(join(home, "check"));
writeFileSync(join(home, "check", "default.cfg"), "// nothing\n");

const settings = {
  dedicated: 1,
  com_standalone: 1,
  com_basegame: "check",
  fs_basepath: home,
  fs_homepath: home,
  net_ip: "127.0.0.1",
  net_port: 27999,
  com_ansiColor: 1,
};
const args = Object.entries(settings).flatMap(([name, value]) => ["+set", name, String(value)]);
const server = spawn(resolve(process.argv[2]), args, { cwd: home, stdio: "pipe" });
let said = "";
for (const stream of [server.stdout, server.stderr]) stream.on("data", (data) => (said += data));
const fail = (why) => {
  console.error(`${why}\n---\n${said}`);
  server.kill("SIGKILL");
  process.exit(1);
};
const late = setTimeout(() => fail("The server didn't stop when told to."), 20_000);
server.on("error", (error) => fail(error.message));

// Two lines at once. Windows' own reader also puts a line in two halves together and drops one too long to be a command.
const windows = process.platform === "win32";
server.stdin.write("echo first-line\necho second-line\n");
if (windows) {
  setTimeout(() => server.stdin.write(`echo ${"x".repeat(2000)}\r\necho third`), 1000);
  setTimeout(() => server.stdin.write("-line\r\n"), 2000);
}
setTimeout(() => server.stdin.write("quit\n"), 3000);

server.on("close", (code) => {
  clearTimeout(late);
  for (const line of ["first-line", "second-line", ...(windows ? ["third-line"] : [])])
    if (!said.includes(line)) fail(`The server never read ${line}.`);
  if (code !== 0) fail(`The server stopped with code ${code}.`);
  console.log("The server reads its commands from a pipe.");
});
