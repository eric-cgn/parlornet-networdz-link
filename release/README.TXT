ParlorNet Link 1.0
==================

ParlorNet Link connects Networdz 2.0 to a ParlorNet parlor, where you play
Grid Words with other Networdz players and with players on the web, by
telnet and on other computers, or against the parlor's computer player.

Networdz plays over the Internet with one copy as the host. The host
connects to each of the other players' copies, which wait in Answer Mode.
On a parlor, the parlor is always the host, but a parlor never connects to
your PC. ParlorNet Link makes both connections for you: it connects to
Networdz waiting in Answer Mode on your PC, then to the parlor, and passes
everything between them. To the parlor, your Networdz looks as if it had
called in.

Web page: http://docs.parlornet.org/clients/networdz.html


Requirements
------------

- Windows 3.1 or later: Windows 3.1, Windows for Workgroups 3.11,
  Windows 95, 98 or ME.
- Windows Sockets (Winsock) TCP/IP, the same software Networdz uses to
  play over the Internet, such as Trumpet Winsock, NetManage Chameleon,
  Microsoft TCP/IP-32 or the TCP/IP that comes with Windows 95.
- Networdz 2.0, set up for the parlor as the parlor's Networdz page says
  (load PARLOR.CFG with Options, Configuration).
- An account on the parlor, which you make on its web site or by telnet.


Installing
----------

Copy PNLINK.EXE into any directory, such as C:\NETWORDZ. To start it from
Program Manager, choose File, New, Program Item and type its path. It
needs no other files. It keeps its settings in PNLINK.INI in your Windows
directory.


Playing on the parlor
---------------------

1. If you dial in to the Internet, connect first.
2. Start Networdz. Choose Options, Communicate, choose Answer Mode, type
   your name and choose Connect. Networdz says "Waiting for Connection".
   Choose OK.
3. Start ParlorNet Link. The parlor is parlornet.org, port 6516, unless
   you play on another parlor. Choose Connect. ParlorNet Link says
   "Connected to the parlor", and the parlor greets you in Networdz.
4. In Networdz, choose Options, Chat and type /signin NAME PASSWORD.
   Then type /invite NAME to play someone, /invite bot to play the
   computer, /open to let anyone sit down, or /list and /join TABLE.
   The game starts in Networdz once everyone is seated. /help lists the
   other commands.

You can minimize ParlorNet Link while you play, but leave it running until
you are done.


Playing again
-------------

When the parlor or Networdz ends the connection, ParlorNet Link shows why
and waits for Networdz to answer again. Networdz takes one connection each
time you choose Connect in its Communicate box. To play again, close any
message Networdz shows, choose Options, Communicate, choose Answer Mode
and Connect (if the box shows Disconnect, choose Disconnect first), and
then OK. ParlorNet Link connects again by itself.

To stop, choose Disconnect in ParlorNet Link, or close it.


The window
----------

Parlor, Port     The parlor's name or address, and its Networdz port.
Networdz port    The port Networdz answers on in your PC. ParlorNet Link
                 reads it from NETWORDZ.INI in your Windows directory
                 ([Remote] Internet Protocol Port=). Without that line
                 Networdz answers on port 22, and so does ParlorNet Link.
Status           What ParlorNet Link is doing, and what to do next.

ParlorNet Link remembers what you type in PNLINK.INI when you choose
Connect.


Winsock notes
-------------

ParlorNet Link uses only the Windows Sockets 1.1 functions that every
Winsock has, and it never makes Windows wait while it waits for the
network.

It reaches Networdz at 127.0.0.1, the address a PC uses for itself. Some
Winsocks for Windows 3.1, Trumpet Winsock among them, do not answer at
that address; ParlorNet Link then tries your PC's own address, which it
asks your Winsock for. If neither works, give it the address Networdz
shows in its Communicate box after you choose Connect there: add these
lines to PNLINK.INI (in your Windows directory), with your PC's address:

    [ParlorNet Link]
    NetwordzAddress=192.168.1.10

With a dial-up account that gives your PC a new address on every call,
remove the line again when you hang up.

Nothing else needs to be set for any Winsock.


If something goes wrong
-----------------------

"Windows Sockets (WINSOCK.DLL) could not be loaded": Winsock is not
installed, or WINSOCK.DLL is not in your Windows directory or on your PATH.
Networdz needs the same file.

"Waiting for Networdz" for a long time: Networdz is not in Answer Mode,
or it answers on another port. Check the Networdz port.

"Waiting for Networdz to answer": Networdz has a message open, which it
answers after you close it, or it has kept an earlier connection: in its
Communicate box, choose Disconnect, then Connect.

"Cannot find the parlor": check the parlor's name, and that you are
connected to the Internet.

To keep a log for a report, add Log=C:\PNLINK.LOG to the [ParlorNet Link]
section of PNLINK.INI. Trace=1 adds every byte passed along, which shows
your chat and your sign-in, so remove it again before you send the log to
anyone.


About ParlorNet Link
--------------------

ParlorNet Link is part of ParlorNet, a server for period game programs.
Its source is at https://github.com/eric-cgn/parlornet-networdz-link.

Networdz is by Lance Frohman. ParlorNet is not affiliated with Networdz's
author, and ParlorNet Link contains none of Networdz.


License
-------

MIT License

Copyright (c) 2026 OneInAMillion Software

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
