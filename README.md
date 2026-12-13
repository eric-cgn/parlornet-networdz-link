# ParlorNet Link

**ParlorNet Link** is a small Windows 3.1 program that connects *Networdz 2.0* (Lance Frohman, 1996) to a ParlorNet parlor. It runs beside Networdz on the player's PC, connects to Networdz waiting in Answer Mode on that PC, connects to the parlor's Networdz port, and passes the bytes between them both ways. To the parlor it looks like a copy of Networdz that dialed out, so the server needs nothing new.

Networdz is not included here, and nothing of it is: no file, no byte and no code. ParlorNet Link is ParlorNet's own code, under the MIT license.

ParlorNet Link is part of [ParlorNet](https://github.com/eric-cgn/parlornet), a server for period game programs. This repository holds the program and its build; the ParlorNet repository holds the server, its Networdz extension and the Networdz page of its docs ([docs/clients/networdz.md](https://github.com/eric-cgn/parlornet/blob/main/docs/clients/networdz.md)).

## Why it is needed

Networdz plays peer to peer. One copy is the host ("Local / Dial Mode"): it deals, judges the words and connects out to each other player's copy, which waits in "Answer Mode". On a parlor the parlor is always the host, and a parlor never connects in to a player's machine. Something on the player's side has to make both connections, and that is all ParlorNet Link does.

## What it runs on

Windows 3.1 or later with any Windows Sockets 1.1 stack: Windows 3.1 and Windows for Workgroups 3.11 with Trumpet Winsock, NetManage Chameleon, Microsoft TCP/IP-32 or another Winsock, and Windows 95, 98 and ME with their own TCP/IP. It is a 16-bit Windows application (NE), so the 32-bit editions of Windows NT, 2000 and XP should run it too. It has been run under Wine 8.0 only (see Testing); no real copy of Windows has run it yet.

The program is about 12 KB. It needs no other files and no C library, and keeps its settings in `PNLINK.INI` in the Windows directory.

## What Networdz supports for network play

Networdz 2.0 plays over TCP/IP through Winsock and nothing else. Its help file says it plays "over a network/LAN (TCP/IP protocol) or over the Internet", names Winsock as "the program that connects a Windows program to the Internet", and lists "SPRY/Internet in a box, Trumpet, Netmanage Chameleon, and Microsoft" as Winsocks. The program loads `WINSOCK.DLL` when it is asked to connect (its message for a missing one is "Could not load WINSOCK"), and the Winsock functions it names are `gethostname`, `gethostbyname`, `socket`, `bind`, `getsockname`, `listen`, `WSAAsyncSelect`, `connect`, `accept`, `recv` and `send`: a TCP host that connects out, and a guest that listens. "Local / Dial Mode" is the host's role, dialing out over TCP; it is not a modem. There is no serial, modem, IPX or NetBIOS play. A player on a modem reaches the Internet through a dial-up Winsock (SLIP or PPP), and Networdz plays over that Winsock like any other.

So ParlorNet Link has one transport to support, Winsock 1.1 TCP/IP, on whatever stack the PC has:

| Stack | Networdz | ParlorNet Link |
|---|---|---|
| Wine 8.0's `WINSOCK.DLL` (Debian 12, 32-bit) | played whole games through the Link | tested: games to the end, see Testing |
| Trumpet Winsock 2.x (Windows 3.1) | named in its help file | untested; loopback fallback below |
| NetManage Chameleon (Windows 3.1) | named in its help file | untested; nothing to set |
| Microsoft TCP/IP-32 (Windows for Workgroups 3.11) | "Microsoft" in its help file | untested; nothing to set |
| SPRY Internet in a Box | named in its help file | untested; nothing to set |
| Windows 95, 98, ME (`WINSOCK.DLL` over `WSOCK32.DLL`) | "Windows 3.1 and later" | untested; nothing to set |

## How it works

- **Winsock.** `WINSOCK.DLL` is loaded with `LoadLibrary` the first time the player chooses Connect, not at start, since loading it makes some dial-up stacks dial. Its functions are taken by the ordinals the Windows Sockets 1.1 specification gives them (`WSAStartup` 115, `connect` 4, and so on), the numbers every stack's import library uses. The Link calls only Winsock 1.1 functions every stack has: `WSAStartup`, `WSACleanup`, `WSAGetLastError`, `socket`, `connect`, `recv`, `send`, `closesocket`, `WSAAsyncSelect`, `WSAAsyncGetHostByName`, `WSACancelAsyncRequest` and `gethostname`. Every socket is non-blocking through `WSAAsyncSelect`, and names are looked up with `WSAAsyncGetHostByName`, so Windows never waits on the network.
- **Quirks of the stacks.** A connect that a stack completes at once is treated as connected; a first `FD_WRITE` or `FD_READ` before `FD_CONNECT` (as some stacks send) counts as the connection; `FD_CONNECT` twice is ignored; data still unread when `FD_CLOSE` comes is read and passed on before the other side is closed; a `recv` that would block after a notice is not an error. Each new socket gets the next of 32 window messages, so a notice still queued for a closed socket is never taken for a new socket that Winsock gave the same number.
- **Reaching Networdz.** Networdz answers on the port in `NETWORDZ.INI` (`[Remote]`, `Internet Protocol Port=`), or on port 22 without that line; the Link reads the same line, and its window shows the port. It tries `127.0.0.1` first. A stack without loopback (some Windows 3.1 stacks, Trumpet Winsock reportedly among them) gives an error or never answers there, so after six seconds, or at once on an error other than a refusal, it tries the PC's own address: `gethostname`, then `WSAAsyncGetHostByName` on that name, or the name itself when it is a dotted address. `NetwordzAddress=` in `PNLINK.INI` names the address outright. Whichever address worked is tried first the next time. A refusal means Networdz is not answering yet, and the Link tries again every three seconds.
- **Hearing Networdz answer.** A copy in Answer Mode keeps listening after it has taken its one connection but never takes another, and after its host has gone it takes none at all until its player chooses Disconnect and Connect in its Communicate box (both seen in the lab). So a connection that succeeds does not show that Networdz is answering. Before calling the parlor the Link sends the copy `X 3 'C' 3` ("you are seat 3") and waits for the copy's `D`, its player's name. The parlor then tells the copy its real seat (`X 1`), which the copy answers again with `D`, as at a game's start; the copy only drops what comes with an `X` for the seat it already has, which is why the Link's seat differs from the parlor's. The Link drops the copy's first `D` and passes everything else along unchanged. While it waits it holds its one connection, since a copy with a message box open (Networdz shows its registration notice after each game, among others) takes the connection but answers only once the box is closed; if no name comes in two minutes it closes the connection and tries again.
- **The parlor.** Once Networdz has answered, the Link looks up the parlor and connects to it, trying four times, ten seconds apart, if it does not answer. Then it passes bytes both ways (2 KB waiting in each direction, reading from one side only while the other has room) until either side closes, passes on what is left, closes the other side and goes back to waiting for Networdz. It reads Networdz's message framing from the parlor's side only to show the parlor's last chat line as the reason when the parlor closes (such as "Goodbye." after `/quit`).
- **When a session ends.** A copy whose host sends `Z` ("The Host has quit", as the parlor does after `/quit`) closes its listener and goes back to Local / Dial Mode, and a copy whose player chooses Disconnect sends `Z` itself before it closes. The Link reads `Z` in both directions so that it names the side that ended the session, whichever close Winsock reports first.
- **One connection.** A copy of Networdz in Answer Mode takes one connection, and a PC runs one copy on the port, so the Link relays one connection at a time. A second Link on the same PC brings the first one's window forward.

## Using it

The player's README, [release/README.TXT](release/README.TXT), has the steps. In short: start Networdz, choose Options, Communicate, Answer Mode and Connect; start ParlorNet Link and choose Connect; then type `/signin NAME PASSWORD` in Networdz's Chat window. To play again after a session ends, choose Disconnect and Connect in Networdz's Communicate box, and the Link connects again by itself.

`PNLINK.INI`, in the Windows directory, `[ParlorNet Link]` section:

| Key | Meaning |
|---|---|
| `Parlor`, `Port` | the parlor (`parlornet.org`, `6516`), saved on Connect |
| `NetwordzPort` | Networdz's port, saved only when it differs from `NETWORDZ.INI`'s |
| `NetwordzAddress` | the address to reach Networdz at, in place of `127.0.0.1` and the PC's own |
| `Log` | a log file of what the Link does, such as `C:\PNLINK.LOG` |
| `Trace` | `1`: the log also has every byte passed along, in hex (`N>P` from Networdz, `P>N` from the parlor) |

## Getting it

The release files are on this repository's GitHub Releases, with their SHA-256 and MD5 sums:

- `PNLINK.EXE`, the program;
- `README.TXT`, the player's README with the license, with DOS line endings;
- `PNLINK.ZIP`, both of them in a ZIP archive (stored, so any unzip of the time opens it).

## Building

You need Docker and Python 3. The program is built with Open Watcom C 2.0 (the [open-watcom-v2](https://github.com/open-watcom/open-watcom-v2) project's 2026-11-01 build): its 16-bit compiler `wcc`, assembler `wasm`, resource compiler `wrc` and linker `wlink`, with its Windows 3.x headers and import library. `tools/toolchain/Dockerfile` makes the toolchain image from that build's `ow-snapshot.tar.xz`, pinned by its SHA-256, on Alpine 3.25 pinned by digest. From the top of the repository:

```sh
tools/build.sh
```

It writes `build/PNLINK.EXE` and puts the release files in `build/release/`: `PNLINK.EXE`, `README.TXT`, `PNLINK.ZIP` and `SHA256SUMS` and `MD5SUMS` of the three. The version comes from `VERSION`. Two clean builds are byte for byte the same: the icon is drawn by `tools/mkicon.py`, the build date that `wrc` writes into the version resource is cleared by `tools/nodate.py`, and the ZIP is written by `tools/mkzip.py` with the release date on its files. `PNLINK_IMAGE` names another toolchain image.

Source: `src/pnlink.c` (the window and the relay), `src/wire.c` (reading Networdz's message framing and dotted addresses, plain C with no Windows calls), `src/start.asm` (the task's start), `src/pnlink.rc` (the window, About box and icon), `src/pnlink.lnk` (the linker's directives).

The program links no C library. `src/start.asm` starts the task the way Windows asks (`InitTask`, `WaitEvent`, `InitApp`), calls `WinMain` and ends with DOS function 4Ch through `DOS3Call`. Open Watcom's own Windows start-up code would do the same with an `INT 21h` of its own, which Windows 3.1 takes but Wine under processor emulation does not. So `PNLINK.EXE` holds only ParlorNet's code, the resources and the import references Windows resolves when it loads the program.

### The toolchain's license

Open Watcom is under the Sybase Open Watcom Public License 1.0 (`license.txt` in the snapshot, kept in the toolchain image at `/opt/watcom/license.txt`). The license allows anyone to use the compiler to build programs. Its conditions for deploying Covered Code (Open Watcom's own code, such as its run-time library, in a program that is distributed) do not arise here, because `PNLINK.EXE` contains none: its link map lists only `start.obj`, `pnlink.obj` and `wire.obj`, and imports from KERNEL and USER. The license also says that using the software means accepting it; this repository uses Open Watcom only to build, and does not include or redistribute it.

## Branches and releases

Changes go into `dev` by pull request, squashed; `main` takes only merges from `dev`, which is how a release is made. Every pull request and every push to `main` builds and tests (`.github/workflows/ci.yml`), and a pull request into `main` fails unless it comes from `dev`. Every push to `dev` publishes a `dev` pre-release that replaces the last one, with files named for the version, `-dev-` and the commit, such as `PNLINK-1.0-dev-46a0304.EXE` (`.github/workflows/dev.yml`).

A push to `main` whose version (the one in `VERSION`) has no release yet runs the release (`.github/workflows/release.yml`): it builds the same way, runs the tests, tags the commit `v<version>` (`v1.0` for 1.0) and publishes the files as a GitHub Release with their sums.

## Testing

`python3 -m unittest discover -s tests` compiles `src/wire.c` with the machine's C compiler and checks the message framing, the chat-line text and the dotted addresses; checks the sources (no Winsock call outside the 1.1 set, by ordinal; every window text in the player's voice); and, once `tools/build.sh` has run, checks the built files: a Windows 3.x NE program under 32 KB that imports only from KERNEL and USER, the version resource and About box, `README.TXT` with DOS line endings, and the ZIP's contents and dates.

It was also run in a lab of Docker containers on an internal network with no way out: the ParlorNet server built from its `main` branch, and stock Networdz 2.0 under Wine 8.0 on 32-bit Debian 12 (user-mode emulation on an ARM Mac), with ParlorNet Link in the same Wine session as Networdz. Turns were played through Networdz's own window, with the mouse, by a script. On 25 November 2026:

- Networdz in Answer Mode, checked directly first: it takes one connection and keeps listening without ever taking a second; once its host has gone it takes none until its player chooses Disconnect and Connect; after `Z` from its host it stops listening and goes back to Local / Dial Mode; with a message box open it answers only after the box is closed; without a port line in `NETWORDZ.INI` it listens on port 22.
- A whole game against the parlor's bot, to the end: 369 to 400, the same in Networdz ("Computer WINS!") and on the parlor ("bot wins, 369/400"), with a word the parlor refused (Networdz showed "BIE is not in the dictionary" and took the tiles back), an exchange of two tiles, and passes with the bag empty. In a second game against the bot a chat line from Networdz reached the table, and `/resign` ended it.
- A game of three: two Networdz PCs, each with its own Link (one Networdz answering on 6516, the other on port 22 with no line in its `NETWORDZ.INI`, which its Link read), and a player on the 1997 web pages, who went out to end it: 196, 215 and 254 in both copies of Networdz and on the parlor. A chat line from one Networdz showed in the other and at the table.
- Ending and starting again: `/quit` (the Link showed "The parlor closed the connection: Goodbye." and Networdz "The Host has quit"); Disconnect in Networdz's Communicate box (the Link named Networdz as the side that closed); Disconnect in the Link, then Connect while Networdz still kept the old connection (the Link waited with its hint, and connected by itself once Networdz was told Disconnect and Connect). Each time the Link went back to waiting and connected again by itself.
- Reaching Networdz at the PC's own address: with `NetwordzAddress=` naming it, and with a test build whose loopback address was one that never answers (`10.255.255.1`), which fell back to the address it found through `gethostname` and `WSAAsyncGetHostByName`.
- A parlor name that does not exist: four lookups ten seconds apart, then "Cannot find the parlor".

The games were played with builds of the same day; the 1.0 build then connected, signed in, chatted and played turns against the bot, and went through the unknown name again. Two clean builds of 1.0 are byte for byte the same.

What has not been tested: any real copy of Windows 3.1, Windows for Workgroups, Windows 95, 98 or ME, or Windows NT; any real Winsock stack (Trumpet Winsock, NetManage Chameleon, Microsoft TCP/IP-32, SPRY and the others) and so the stacks' own quirks; a Winsock without loopback (the fallback ran only with a test build under Wine, which has loopback); a connect that times out rather than fails at once; and a dial-up connection.

## The game

*Networdz* is by Lance Frohman of San Francisco. ParlorNet Link is not affiliated with him and contains none of Networdz; it only passes along what Networdz and the parlor send each other, and reads the size of each message and the text of chat lines.

## License

ParlorNet Link is ParlorNet's own code, under the MIT license; see [LICENSE](LICENSE). The release README carries the same text.

The MIT License covers ParlorNet Link's code. It doesn't cover the name ParlorNet Link, its icons or its branding, and OneInAMillion Software keeps all rights to those. If you fork ParlorNet Link, give it a new name and icon. You can (and are encouraged to) say it's based on ParlorNet Link.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).
