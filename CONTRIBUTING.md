# Contributing to ParlorNet Link

Contributions are welcome: a fix, a test, a report of the Link on a PC, a Windows version or a Winsock it has not been tried on, or a correction to the docs. ParlorNet Link is part of [ParlorNet](https://github.com/eric-cgn/parlornet); changes to the server, its Networdz extension, its docs site or the Networdz page there go to the ParlorNet repository, and its [CONTRIBUTING.md](https://github.com/eric-cgn/parlornet/blob/main/CONTRIBUTING.md) applies here too.

Pull requests go to the `dev` branch; `main` takes only merges from `dev`, as releases (see Branches and releases in the README). Before you send a change, build it with `tools/build.sh` and run `python3 -m unittest discover -s tests`. A change to what the Link sends or reads needs a test, and a run with the real program (see Testing in the README).

A report from a real PC is most useful with the stack's name and version, the Windows version, and a log: `Log=C:\PNLINK.LOG` in the `[ParlorNet Link]` section of `PNLINK.INI`. Leave `Trace=1` out of a log you share, since it records your chat and your sign-in.

## Names, trademarks and terms

Networdz is someone else's program, and its name belongs to its owner. The Link uses the name only to say which program it connects. Please do the same in anything you contribute: describe the game in your own words, and don't copy its artwork or look.

Many period programs also came with terms: a license, a shareware notice, a service's terms of use. Some of those terms rule out the kind of study or change that working with ParlorNet would need, and some programs can't be part of ParlorNet at all because of them. Before working on the game, read the terms it came with, and work only in ways those terms allow. Don't accept terms on someone else's behalf, and don't contribute anything learned in a way the terms forbid.

This project won't accept contributions that infringe trademarks, break agreements, or otherwise run afoul of legal or social obligations, including the respect owed to the people and communities who made and still keep these games alive. Where exactly those lines fall depends on the program, the terms and the circumstances, and the project's maintainers make the final call. If you're not sure, ask before you start, or leave it out. A contribution can be declined or removed later if it turns out to cross one of these lines.

## Other people's software

The Link never hosts, bundles or redistributes Networdz, and it never includes code, files or artwork from it. It holds only what it needs to pass Networdz's messages along: the size of each message type and where a chat line's text is. Nothing that carries the game's bytes will be accepted: no copy of the game, no part of its files, no capture of its traffic beyond what a test needs to state, in the source, the tests, the docs or the release files. The Link's code is its own, under its MIT license, and links no library of the compiler's.
