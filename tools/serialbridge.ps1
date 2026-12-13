<#
  tools/serialbridge.ps1 - A SERIAL PORT ON A SOCKET, BYTE FOR BYTE (2026-09-29). tools/psxlink.js talks to a real
  PlayStation through this: the FTDI cable's COM port opened at 115,200 baud 8N1 (Unirom's rate), and every byte
  passed both ways unchanged to one client at a time on 127.0.0.1:<Port>.

  Why not nops' own /bridge: its monitor treats 00h as an escape (00h 00h is one 00h, 00h 'p' a PCdrv request) and
  consumes what follows, so a DUMP's zero bytes do not survive it (NOTPSXSerial Bridge.cs, MonitorSerial). This is
  .NET's System.IO.Ports.SerialPort, which Windows PowerShell 5.1 has built in: nothing to install.

  Bytes the console sends while no client is connected are kept (up to 1 MB) and handed to the next one, so what a
  program printed between two commands is not lost.

    powershell -NoProfile -ExecutionPolicy Bypass -File tools/serialbridge.ps1 -Com COM3 [-Baud 115200] [-Port 3335]
    ... -Com tcp:127.0.0.1:3334     the device end on a socket instead (tools/virtualconsole.js): how it was tested

  A rate on <Port + 1>, the number in ASCII, moves the open port there and answers one byte (2026-10-31): nugget's monitor
  changes its line rate inside a window of about a second (its PROTOCOL.md 2.5), too short to reopen the port.

  THE CONSOLE'S LINES (2026-11-15, for the console queue and the rack page): the Pico reports the console's RTS as DCD and its DTR
  as DSR (SERIAL_STATE, pico-serial main.c / port2.c / pioport.c), and this window already holds the port open - so it reads them
  (GetCommModemStatus, every 200 ms) and writes console-queue/lines/<Port>.json: rts (the console's RTS, from DCD), dtr (its DTR,
  from DSR), when they last changed, and a "seen"
  stamp every 5 s (a stale one is a bridge that stopped). Each change is one line in console-queue/lines/<Port>.log. No second
  client on the console's port and nothing on the wire: a test running there is not touched.

  LINK HEALTH (2026-11-16, docs/TOOL-IDEAS.md 7: board B's consoles stall ~5 minutes and recover by themselves, cause open, NOT a
  USB drop - and tools/pstatus.js changes the port's rate to look, which cannot be done mid-job): this window counts what it
  passes, so a stall is caught passively. Every second it rewrites console-queue/lines/<Port>-link.json (bytes each way since the
  bridge started, seconds since the last byte each way, a client on the socket or not, the rate, failed writes to the device,
  "seen") and, while a client is connected or anything changed that second, appends one line to
  console-queue/lines/<Port>-link-<UTC date>.log:
    2026-11-16T12:34:56Z in 120 out 4 total 123456/789 since_in 0.3 since_out 1.2 client 1 baud 115200 [WRITE-FAILED n] [QUIET]
  in = console -> PC this second, out = PC -> console. QUIET marks the stall's signature: a client on the port, the PC's last byte
  newer than the console's, and nothing back for 10 s or more (a long silent test reads the same way - a flag, not a verdict).
  An idle bridge with no client writes nothing to the log. A device read failure (the USB side going away) is a line of its own
  before the window exits. Nothing here touches the bytes or their timing: counters, and a thread that only reads them.

  -FanOut (2026-11-24, the console fuzzer: "at 00:50Z cart-v3's boot test held 3440 while my batch ran, so my capture got 0
  bytes"): for the DB-25 Picos only (tools/rackup.js passes it on the bridgeports.json "dbcap" rows). Every connected client gets
  a copy of every byte the device sends, and any client's bytes go to the device (one client's write at a time, never interleaved
  inside a write). The backlog goes to the first client that connects while none is. A console's bridge never takes it: two
  programs talking to one console's runner is the thing the one-client rule exists to stop.

  THE STIM CHANNEL (2026-11-24, the console fuzzer's first STIM run on the 1001: hwrunner held 3415's data channel for its test,
  so pico-serial v7.05's "STIM P3 v7.05" banner went to hwrunner - "runner: wanted DONE, got STIM" - and tools/sio1stim.js never
  saw it). A rate word of 1263 / 1264 (a PIO port's status rate + 60: STIM MODE, pioport.c) puts this bridge in STIM mode BEFORE the
  word reaches the Pico. Until 1273 / 1274 (+ 70) or any ordinary rate (9,600 and up), everything the Pico sends goes to the client
  on <Port + 2> alone (kept, up to 1 MB, until one connects: in STIM mode the Pico sends nothing of the console's), that client's
  bytes go to the Pico, and the data client's bytes are dropped (they would read as STIM commands) - so a test running on the
  console keeps its data client and only sees silence for the window. Outside STIM mode <Port + 2> takes nothing.

  WHO CONNECTED (2026-12-02, the enforced-reservation plan, main's (a)-(c): admission by PROCESS, LOG mode for a day first): with
  -Admit log every connection to <Port> (and the fan-out's, <Port + 1>'s rate word and <Port + 2>'s STIM channel) is looked up in
  Windows' TCP table (GetExtendedTcpTable: the row whose local port is the client's), and the client's process is followed up its
  parents (NtQueryInformationProcess: the parent, the command line; a parent created after its child is a reused number and ends
  the walk). One JSON line a connection goes to <lines dir>/<Port>-clients.jsonl: when, the channel, the pid, the chain (pid, exe,
  command line, up to 8), the verdict ENFORCE would give - "queue" (a parent is `consolequeue.js watch`), "hold" (console-queue/
  HOLD-<Port> exists, its text kept), "open" (console-queue/grants/OPEN exists) or "would-refuse" - and the look-up's own ms.
  Nothing is refused in log mode: the connection is served exactly as before, the look-up done after the accept. THE MODE comes
  from console-queue/grants/MODE ("log"; absent or anything else = off), read at each connection, so the running bridges change
  mode without a restart - their loops' command lines never change (tools/bridges.ps1); -Admit log / off overrides the file (tests).
  tools/bridgeclients.js reads the files (the day's would-refuse list by tool). -LinesDir moves the lines folder (tests:
  experiments/bridgeadmittest.js).

  ENFORCE (2026-12-13, main's go): with -Admit enforce, or grants/MODE "enforce", a connection that log mode calls "would-refuse"
  is refused - one line to the client naming the allow list (the rate word: a 0 byte), then closed, the client being served left
  alone - and logged as "refused". console-queue/grants/ALLOW lists scripts that may always connect, one path a line ('#'
  comments), matched in the command line of the client or a parent ("allow"): the rack page's tools/db25map.js and dbsend.js.
  It fails OPEN: a look-up that errors, or a process whose command line cannot be read, is served - a bridge fault must never
  lock every session out of the consoles. grants/OPEN lets everyone in; deleting MODE turns it all off, no restart.
#>
param([string]$Com = 'COM3', [int]$Baud = 115200, [int]$Port = 3335, [switch]$FanOut, [ValidateSet('auto', 'off', 'log', 'enforce')][string]$Admit = 'auto', [string]$LinesDir = '')

$src = @"
using System;
using System.IO;
using System.IO.Ports;
using System.Net;
using System.Net.Sockets;
using System.Threading;

public static class Who {   // WHO CONNECTED (header)
  [System.Runtime.InteropServices.DllImport("iphlpapi.dll")] static extern uint GetExtendedTcpTable(IntPtr t, ref int len, bool sort, int af, int cls, uint r);
  [System.Runtime.InteropServices.DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint access, bool inherit, int pid);
  [System.Runtime.InteropServices.DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
  [System.Runtime.InteropServices.DllImport("kernel32.dll")] static extern bool GetProcessTimes(IntPtr h, out long c, out long e, out long k, out long u);
  [System.Runtime.InteropServices.DllImport("kernel32.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode)] static extern bool QueryFullProcessImageName(IntPtr h, int f, System.Text.StringBuilder s, ref int n);
  [System.Runtime.InteropServices.DllImport("ntdll.dll")] static extern int NtQueryInformationProcess(IntPtr h, int cls, IntPtr buf, int len, out int ret);
  const uint QUERY_LIMITED = 0x1000;
  static int Net16(uint v) { return (int)(((v & 0xFF) << 8) | ((v >> 8) & 0xFF)); }
  /* the pid that owns the 127.0.0.1 connection whose local port is the client's ephemeral port and whose remote port is ours */
  public static int PidOf(int clientPort, int ourPort) {
    int len = 0; GetExtendedTcpTable(IntPtr.Zero, ref len, false, 2, 5, 0);
    for (int tries = 0; tries < 3; tries++) {
      len += 4096; IntPtr buf = System.Runtime.InteropServices.Marshal.AllocHGlobal(len);
      try {
        if (GetExtendedTcpTable(buf, ref len, false, 2, 5, 0) != 0) continue;
        int n = System.Runtime.InteropServices.Marshal.ReadInt32(buf);
        for (int i = 0; i < n; i++) {
          IntPtr row = IntPtr.Add(buf, 4 + i * 24);
          int lp = Net16((uint)System.Runtime.InteropServices.Marshal.ReadInt32(row, 8)), rp = Net16((uint)System.Runtime.InteropServices.Marshal.ReadInt32(row, 16));
          if (lp == clientPort && rp == ourPort) return System.Runtime.InteropServices.Marshal.ReadInt32(row, 20);
        }
        return -1;
      } finally { System.Runtime.InteropServices.Marshal.FreeHGlobal(buf); }
    }
    return -1;
  }
  static string CmdLine(IntPtr h) {
    int need; IntPtr b = System.Runtime.InteropServices.Marshal.AllocHGlobal(16);
    try { NtQueryInformationProcess(h, 60, b, 16, out need); } finally { System.Runtime.InteropServices.Marshal.FreeHGlobal(b); }
    if (need <= 0 || need > (1 << 20)) return null;
    b = System.Runtime.InteropServices.Marshal.AllocHGlobal(need);
    try {
      if (NtQueryInformationProcess(h, 60, b, need, out need) != 0) return null;
      int l = System.Runtime.InteropServices.Marshal.ReadInt16(b) & 0xFFFF; IntPtr p = System.Runtime.InteropServices.Marshal.ReadIntPtr(b, IntPtr.Size);
      return System.Runtime.InteropServices.Marshal.PtrToStringUni(p, l / 2);
    } finally { System.Runtime.InteropServices.Marshal.FreeHGlobal(b); }
  }
  /* pid, exe, command line, then its parent's ... up to 8; a parent created after its child is another program on a reused number */
  public static System.Collections.Generic.List<string[]> Chain(int pid) {
    var list = new System.Collections.Generic.List<string[]>(); long childMade = long.MaxValue;
    for (int depth = 0; depth < 8 && pid > 4; depth++) {
      IntPtr h = OpenProcess(QUERY_LIMITED, false, pid);
      if (h == IntPtr.Zero) { list.Add(new string[] { pid.ToString(), "?", null }); break; }
      try {
        long made, e, k, u; GetProcessTimes(h, out made, out e, out k, out u);
        if (made > childMade) break;
        var sb = new System.Text.StringBuilder(1024); int sz = sb.Capacity; string exe = QueryFullProcessImageName(h, 0, sb, ref sz) ? Path.GetFileName(sb.ToString()) : "?";
        list.Add(new string[] { pid.ToString(), exe, CmdLine(h) });
        IntPtr pbi = System.Runtime.InteropServices.Marshal.AllocHGlobal(6 * IntPtr.Size); int got;
        try { if (NtQueryInformationProcess(h, 0, pbi, 6 * IntPtr.Size, out got) != 0) break; pid = (int)System.Runtime.InteropServices.Marshal.ReadIntPtr(pbi, 5 * IntPtr.Size).ToInt64(); }
        finally { System.Runtime.InteropServices.Marshal.FreeHGlobal(pbi); }
        childMade = made;
      } finally { CloseHandle(h); }
    }
    return list;
  }
  public static string Esc(string s) {
    if (s == null) return "null";
    var b = new System.Text.StringBuilder("\""); foreach (char ch in s) { if (ch == '"' || ch == '\\') b.Append('\\').Append(ch); else if (ch < ' ') b.Append("\\u").Append(((int)ch).ToString("x4")); else b.Append(ch); }
    return b.Append('"').ToString();
  }
  public static string mode = "off", dir = null, qdir = null; static readonly object fileGate = new object();
  /* one connection, looked up and written (log mode: served whatever it says) */
  static bool Allowed(System.Collections.Generic.List<string[]> chain) {
    string[] lines; try { lines = File.ReadAllLines(Path.Combine(Path.Combine(qdir, "grants"), "ALLOW")); } catch { return false; }
    foreach (var l in lines) {
      var e = l.Trim().Replace('\\', '/').ToLowerInvariant();
      if (e.Length == 0 || e[0] == '#') continue;
      foreach (var p in chain) if (p[2] != null && p[2].Replace('\\', '/').ToLowerInvariant().Contains(e)) return true;
    }
    return false;
  }
  /* the one line a refused client gets; what it sent is drained (a few reads at most) so the close does not reset the line away */
  public static void Refuse(TcpClient c) {
    try {
      var s = c.GetStream(); var b = System.Text.Encoding.ASCII.GetBytes("serialbridge: REFUSED - no queue job, hold or allow-list entry for this process (console-queue/grants/ALLOW)\r\n");
      s.Write(b, 0, b.Length); c.Client.Shutdown(System.Net.Sockets.SocketShutdown.Send);
      s.ReadTimeout = 300; var d = new byte[4096]; for (int i = 0; i < 8 && s.Read(d, 0, d.Length) > 0; i++) { }
    } catch { }
    try { c.Close(); } catch { }
  }
  public static bool Seen(TcpClient c, int port, string ch) {   // false: refuse it (enforce)
    if (dir == null) return true;
    bool serve = true;
    var sw = System.Diagnostics.Stopwatch.StartNew(); string line;
    string m = mode;
    if (m == "auto") { try { m = File.ReadAllText(Path.Combine(Path.Combine(qdir, "grants"), "MODE")).Trim(); } catch { m = "off"; } }   // THE MODE (header)
    if (m != "log" && m != "enforce") return true;
    try {
      int cport = ((IPEndPoint)c.Client.RemoteEndPoint).Port, pid = PidOf(cport, ((IPEndPoint)c.Client.LocalEndPoint).Port);
      var chain = pid > 0 ? Chain(pid) : new System.Collections.Generic.List<string[]>();
      string verdict = "would-refuse", hold = null;
      foreach (var p in chain) if (p[2] != null && System.Text.RegularExpressions.Regex.IsMatch(p[2], "consolequeue\\.js\"?\\s+watch")) verdict = "queue";
      string hf = Path.Combine(qdir, "HOLD-" + port);
      if (verdict != "queue" && File.Exists(hf)) { verdict = "hold"; try { hold = File.ReadAllText(hf); if (hold.Length > 300) hold = hold.Substring(0, 300); } catch { } }
      if (verdict == "would-refuse" && File.Exists(Path.Combine(Path.Combine(qdir, "grants"), "OPEN"))) verdict = "open";
      if (verdict == "would-refuse" && Allowed(chain)) verdict = "allow";
      if (verdict == "would-refuse" && m == "enforce" && chain.Count > 0 && chain[0][2] != null) { verdict = "refused"; serve = false; }
      var cs = new System.Text.StringBuilder("[");
      for (int i = 0; i < chain.Count; i++) cs.Append(i > 0 ? ", " : "").Append("{\"pid\": " + chain[i][0] + ", \"exe\": " + Esc(chain[i][1]) + ", \"cmd\": " + Esc(chain[i][2]) + "}");
      line = "{\"t\": \"" + DateTime.UtcNow.ToString("o") + "\", \"port\": " + port + ", \"ch\": \"" + ch + "\", \"pid\": " + pid + ", \"verdict\": \"" + verdict + "\""
        + (hold != null ? ", \"hold\": " + Esc(hold) : "") + ", \"chain\": " + cs.Append("]") + ", \"ms\": " + sw.Elapsed.TotalMilliseconds.ToString("0.00", System.Globalization.CultureInfo.InvariantCulture) + "}\n";
    } catch (Exception e) { line = "{\"t\": \"" + DateTime.UtcNow.ToString("o") + "\", \"port\": " + port + ", \"ch\": \"" + ch + "\", \"error\": " + Esc(e.Message) + "}\n"; }
    lock (fileGate) { try { File.AppendAllText(Path.Combine(dir, port + "-clients.jsonl"), line); } catch { } }
    return serve;
  }
}

public static class Boots {   // THE BOOT RECORD (2026-12-03, main's (a), the queue session; tools/bootpath.js): every cart snapshot frame the
  // console sends ("AESNAP01" ... "\nENDSNAP\n", tools/cartsnap.js - the Pre-Boot frame at power-on / RESET, the break frame at the shell)
  // kept whole with the time its first byte came, client or no client, in <lines>/boots/<port>-<time>.bin and a line in
  // <lines>/<port>-boots.jsonl; a runner banner (PSXRUNNER<n>) gets a line too. Rare and small: a few KB a boot, no chatty I/O.
  static readonly byte[] MAGIC = System.Text.Encoding.ASCII.GetBytes("AESNAP01"), TRAIL = System.Text.Encoding.ASCII.GetBytes("\nENDSNAP\n"), BANNER = System.Text.Encoding.ASCII.GetBytes("PSXRUNNER");
  static int magicAt = 0, trailAt = 0, bannerAt = 0; static MemoryStream frame = null; static DateTime frameT; static System.Text.StringBuilder banner = null;
  static bool bootSinceBanner = true;   // a banner is kept only as the first after a frame (or the bridge's start): the queue's 'V' pokes print one every few minutes (2026-12-03: 30 lines a port in 10 min)
  const int CAP = 1 << 18;   // 256 KB: a v4 Pre-Boot frame is ~13 KB; a frame that never ends is cut here and kept as cut
  static void Line(string dir, int port, string json) { try { File.AppendAllText(Path.Combine(dir, port + "-boots.jsonl"), json + "\n"); } catch { } }
  static void EndFrame(string dir, int port, bool whole) {
    try {
      string bd = Path.Combine(dir, "boots"); Directory.CreateDirectory(bd);
      string name = port + "-" + frameT.ToString("yyyyMMdd'T'HHmmss.fff'Z'") + ".bin";
      File.WriteAllBytes(Path.Combine(bd, name), frame.ToArray());
      Line(dir, port, "{\"t\": \"" + frameT.ToString("o") + "\", \"port\": " + port + ", \"kind\": \"aesnap\", \"bytes\": " + frame.Length + ", \"whole\": " + (whole ? "true" : "false") + ", \"file\": \"boots/" + name + "\"}");
    } catch { }
    frame = null; bootSinceBanner = true;
  }
  public static void Feed(int port, string dir, byte[] buf, int n) {
    if (string.IsNullOrEmpty(dir)) return;
    try {
      for (int i = 0; i < n; i++) {
        byte b = buf[i];
        if (frame != null) {
          frame.WriteByte(b);
          trailAt = b == TRAIL[trailAt] ? trailAt + 1 : (b == TRAIL[0] ? 1 : 0);
          if (trailAt == TRAIL.Length) { trailAt = 0; EndFrame(dir, port, true); }
          else if (frame.Length >= CAP) EndFrame(dir, port, false);
          continue;
        }
        magicAt = b == MAGIC[magicAt] ? magicAt + 1 : (b == MAGIC[0] ? 1 : 0);
        if (magicAt == MAGIC.Length) { magicAt = 0; frame = new MemoryStream(); frame.Write(MAGIC, 0, MAGIC.Length); frameT = DateTime.UtcNow; trailAt = 0; continue; }
        if (banner != null) {
          if (b == 10 || banner.Length >= 120) { if (bootSinceBanner) Line(dir, port, "{\"t\": \"" + DateTime.UtcNow.ToString("o") + "\", \"port\": " + port + ", \"kind\": \"runner\", \"line\": " + Who.Esc(banner.ToString()) + "}"); bootSinceBanner = false; banner = null; }
          else if (b >= 32 && b < 127) banner.Append((char)b);
          continue;
        }
        bannerAt = b == BANNER[bannerAt] ? bannerAt + 1 : (b == BANNER[0] ? 1 : 0);
        if (bannerAt == BANNER.Length) { bannerAt = 0; banner = new System.Text.StringBuilder("PSXRUNNER"); }
      }
    } catch { }
  }
}

public static class PsxSerialBridge {
  static readonly object gate = new object();
  static NetworkStream client = null;
  static readonly System.Collections.Generic.List<NetworkStream> clients = new System.Collections.Generic.List<NetworkStream>();   // -FanOut
  static readonly object devGate = new object();
  // THE STIM CHANNEL (header): the mode, its client on port + 2, what the Pico sent before one connected
  static volatile bool stimMode = false; static NetworkStream stimClient = null; static MemoryStream stimBacklog = new MemoryStream();
  static long stimDropped = 0;
  static void RateWord(int r) {   // called with the rate BEFORE it is set, so the Pico's first STIM reply already routes
    if (r == 1263 || r == 1264) { lock (gate) { stimMode = true; } Console.WriteLine("serialbridge: STIM mode (the Pico's replies on port + 2)"); }
    else if (r == 1273 || r == 1274 || r >= 9600) { if (stimMode) Console.WriteLine("serialbridge: STIM mode off (" + Interlocked.Read(ref stimDropped) + " data-client bytes dropped)"); lock (gate) { stimMode = false; stimBacklog.SetLength(0); } }
  }
  static MemoryStream backlog = new MemoryStream();
  // LINK HEALTH (the header): what passed each way and when, read by WatchHealth once a second
  static long inBytes = 0, outBytes = 0, writeFails = 0, lastInTicks = 0, lastOutTicks = 0;
  static string healthDir = null; static int healthPort = 0;

  static string Secs(double s) { return s < 0 ? "-1" : s.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture); }
  /* FEWER WRITES (2026-11-21, main: G: sat at 100% busy at ~1 MB/s, each of the 8 bridges doing ~30-37 KB/s of small writes - a
   * file opened, appended and closed several times a second, and every JSON written twice, .tmp then File.Copy). Now: the link
   * log's lines are kept in memory and appended in one write every LOG_FLUSH_S (a HealthEvent, and the window's exit, flush at
   * once); a JSON is written only when what it says changed - its "seen" stamp alone at most every SEEN_S, inside the 20 s after
   * which tools/consolequeue.js calls a bridge stale - and moved into place with File.Replace (no second copy of the bytes). */
  const int LOG_FLUSH_S = 10, SEEN_S = 10;
  static System.Text.StringBuilder linkBuf = new System.Text.StringBuilder(); static string linkBufFile = null; static DateTime linkFlushed = DateTime.UtcNow;
  static readonly object linkGate = new object();
  static void FlushLink() {
    lock (linkGate) {
      if (linkBuf.Length > 0 && linkBufFile != null) { try { File.AppendAllText(linkBufFile, linkBuf.ToString()); linkBuf.Clear(); } catch { } }
      linkFlushed = DateTime.UtcNow;
    }
  }
  static void LinkLine(string file, string line, bool now) {
    lock (linkGate) {
      if (linkBufFile != null && linkBufFile != file) FlushLink();   // a new day's file: yesterday's lines go to yesterday's
      linkBufFile = file; linkBuf.Append(line);
    }
    if (now || (DateTime.UtcNow - linkFlushed).TotalSeconds >= LOG_FLUSH_S) FlushLink();
  }
  static void WriteJson(string file, string text) {
    try {
      File.WriteAllText(file + ".tmp", text);
      if (File.Exists(file)) { try { File.Replace(file + ".tmp", file, null); return; } catch { } File.Copy(file + ".tmp", file, true); }
      else File.Move(file + ".tmp", file);
    } catch { }
  }
  static void HealthEvent(string what) {
    if (healthDir == null) return;
    DateTime now = DateTime.UtcNow;
    LinkLine(Path.Combine(healthDir, healthPort + "-link-" + now.ToString("yyyy-MM-dd") + ".log"), now.ToString("yyyy-MM-ddTHH:mm:ssZ") + " " + what + "\n", true);
  }
  static void WatchHealth(int port, string dir, Func<int> baud) {
    try { Directory.CreateDirectory(dir); } catch { return; }
    string json = Path.Combine(dir, port + "-link.json"), start = DateTime.UtcNow.ToString("o");
    long pin = 0, pout = 0, pfails = 0; bool pconn = false; int pbaud = -1; string pkey = null; DateTime jwrote = DateTime.MinValue;
    while (true) {
      Thread.Sleep(1000);
      DateTime now = DateTime.UtcNow;
      long ti = Interlocked.Read(ref inBytes), to = Interlocked.Read(ref outBytes), tf = Interlocked.Read(ref writeFails);
      long li = Interlocked.Read(ref lastInTicks), lo = Interlocked.Read(ref lastOutTicks);
      bool conn; lock (gate) { conn = client != null || clients.Count > 0; }
      int b = -1; try { b = baud(); } catch { }
      double sinceIn = li == 0 ? -1 : (now.Ticks - li) / 1e7, sinceOut = lo == 0 ? -1 : (now.Ticks - lo) / 1e7;
      bool quiet = conn && lo > li && sinceOut >= 10;
      if (conn || ti != pin || to != pout || conn != pconn || b != pbaud || tf != pfails) {
        string line = now.ToString("yyyy-MM-ddTHH:mm:ssZ") + " in " + (ti - pin) + " out " + (to - pout) + " total " + ti + "/" + to
          + " since_in " + Secs(sinceIn) + " since_out " + Secs(sinceOut) + " client " + (conn ? 1 : 0) + " baud " + b
          + (tf != pfails ? " WRITE-FAILED " + (tf - pfails) : "") + (quiet ? " QUIET" : "") + "\n";
        LinkLine(Path.Combine(dir, port + "-link-" + now.ToString("yyyy-MM-dd") + ".log"), line, false);
      } else FlushLink();   // nothing this second: what is kept goes out now
      string j = "{\"port\": " + port + ", \"in\": " + ti + ", \"out\": " + to + ", \"sinceIn\": " + Secs(sinceIn) + ", \"sinceOut\": " + Secs(sinceOut)
        + ", \"client\": " + (conn ? 1 : 0) + ", \"quiet\": " + (quiet ? 1 : 0) + ", \"baud\": " + b + ", \"writeFails\": " + tf
        + ", \"bridgeStart\": \"" + start + "\", \"seen\": \"" + now.ToString("o") + "\"}\n";
      // written when the client, the stall flag, the rate or the failures change, and while bytes flow at most every SEEN_S
      string key = (conn ? 1 : 0) + " " + (quiet ? 1 : 0) + " " + b + " " + tf + " " + (ti != pin || to != pout ? 1 : 0);
      if (key != pkey || (now - jwrote).TotalSeconds >= SEEN_S) { WriteJson(json, j); pkey = key; jwrote = now; }
      pin = ti; pout = to; pconn = conn; pbaud = b; pfails = tf;
    }
  }

  static void WatchLines(SerialPort sp, int port, string dir) {
    try { Directory.CreateDirectory(dir); } catch { return; }
    string file = Path.Combine(dir, port + ".json"), log = Path.Combine(dir, port + ".log");
    string start = DateTime.UtcNow.ToString("o"), changed = start;
    int last = -1, changes = 0, wroteSt = -2; DateTime wrote = DateTime.MinValue;
    var pending = new System.Text.StringBuilder();   // FEWER WRITES (header at LOG_FLUSH_S): every change kept, written with the JSON
    while (true) {
      int st = -1;
      try { st = (sp.CDHolding ? 1 : 0) | (sp.DsrHolding ? 2 : 0); } catch { }
      if (st >= 0 && st != last) {   // read every 200 ms as before: each change counted and logged
        string at = DateTime.UtcNow.ToString("o");
        if (last >= 0) { changes++; changed = at; pending.Append(at + " rts " + ((last & 1) != 0 ? 1 : 0) + "->" + ((st & 1) != 0 ? 1 : 0) + " dtr " + ((last & 2) != 0 ? 1 : 0) + "->" + ((st & 2) != 0 ? 1 : 0) + "\n"); }
        last = st;
      }
      double since = (DateTime.UtcNow - wrote).TotalSeconds;
      // the JSON (and the kept changes): on a change at most once a second (a flapping line is one write a second), else every SEEN_S
      if (st >= 0 && ((st != wroteSt && since >= 1) || (pending.Length > 0 && since >= 1) || since >= SEEN_S)) {
        if (pending.Length > 0) { try { File.AppendAllText(log, pending.ToString()); pending.Clear(); } catch { } }
        string json = "{\"port\": " + port + ", \"rts\": " + ((st & 1) != 0 ? 1 : 0) + ", \"dtr\": " + ((st & 2) != 0 ? 1 : 0) + ", \"changed\": \"" + changed + "\", \"changes\": " + changes + ", \"bridgeStart\": \"" + start + "\", \"seen\": \"" + DateTime.UtcNow.ToString("o") + "\"}\n";
        WriteJson(file, json); wrote = DateTime.UtcNow; wroteSt = st;
      }
      Thread.Sleep(200);
    }
  }

  public static void Run(string com, int baud, int port, string linesDir, bool fanOut) {
    Stream dev;
    SerialPort spRef = null;   // the rate, for the health log (null on a tcp: device)
    if (com.StartsWith("tcp:")) {
      string[] hp = com.Substring(4).Split(':');
      var tc = new TcpClient(hp[0], int.Parse(hp[1]));
      tc.NoDelay = true;
      dev = tc.GetStream();
      // a socket device has no rate; its rate channel takes the STIM words alone (experiments/stimchantest.js)
      var trates = new TcpListener(IPAddress.Loopback, port + 1);
      trates.Start();
      var trater = new Thread(() => {
        while (true) {
          using (var c = trates.AcceptTcpClient()) {
            bool let_ = Who.Seen(c, port, "rate");
            var ns = c.GetStream(); var b = new byte[16]; int n = ns.Read(b, 0, b.Length);
            if (!let_) { try { ns.WriteByte(0); } catch { } continue; }
            try { RateWord(int.Parse(System.Text.Encoding.ASCII.GetString(b, 0, n))); ns.WriteByte(1); } catch { ns.WriteByte(0); }
          }
        }
      });
      trater.IsBackground = true; trater.Start();
    } else {
      var sp = new SerialPort(com, baud, Parity.None, 8, StopBits.One);
      sp.Handshake = Handshake.None;
      sp.DtrEnable = true;
      sp.RtsEnable = true;
      sp.ReadTimeout = SerialPort.InfiniteTimeout;
      sp.WriteTimeout = 10000;
      sp.ReadBufferSize = 1 << 20;
      sp.Open();
      dev = sp.BaseStream;
      spRef = sp;
      var rates = new TcpListener(IPAddress.Loopback, port + 1);
      rates.Start();
      var rater = new Thread(() => {
        while (true) {
          using (var c = rates.AcceptTcpClient()) {
            bool let_ = Who.Seen(c, port, "rate");
            var ns = c.GetStream();
            var b = new byte[16];
            int n = ns.Read(b, 0, b.Length);
            if (!let_) { try { ns.WriteByte(0); } catch { } continue; }
            try {
              int r = int.Parse(System.Text.Encoding.ASCII.GetString(b, 0, n));
              if (r == 1263 || r == 1264) RateWord(r);   // STIM on BEFORE the Pico hears it (header)
              sp.BaudRate = r;
              if (!(r == 1263 || r == 1264)) RateWord(r);
              Console.WriteLine("serialbridge: now at " + sp.BaudRate + " baud");
              ns.WriteByte(1);
            } catch (Exception e) { Console.WriteLine("serialbridge: rate refused: " + e.Message); ns.WriteByte(0); }
          }
        }
      });
      rater.IsBackground = true;
      rater.Start();
      var lines = new Thread(() => WatchLines(sp, port, linesDir));
      lines.IsBackground = true;
      lines.Start();
    }
    var listener = new TcpListener(IPAddress.Loopback, port);
    listener.Start();
    healthDir = linesDir; healthPort = port;
    var health = new Thread(() => WatchHealth(port, linesDir, () => spRef != null ? spRef.BaudRate : baud));
    health.IsBackground = true;
    health.Start();
    HealthEvent("bridge start " + com + " at " + baud + " baud");
    { // THE STIM CHANNEL (header): port + 2, one client, used only in STIM mode
      var sl = new TcpListener(IPAddress.Loopback, port + 2);
      sl.Start();
      var st = new Thread(() => {
        while (true) {
          var c = sl.AcceptTcpClient(); c.NoDelay = true; var ns = c.GetStream();
          if (!Who.Seen(c, port, "stim")) { Who.Refuse(c); continue; }
          lock (gate) { if (stimBacklog.Length > 0) { try { ns.Write(stimBacklog.GetBuffer(), 0, (int)stimBacklog.Length); } catch { } stimBacklog.SetLength(0); } stimClient = ns; }
          var sb = new byte[65536];
          try { int n; while ((n = ns.Read(sb, 0, sb.Length)) > 0) { if (!stimMode) continue; lock (devGate) { dev.Write(sb, 0, n); } Interlocked.Add(ref outBytes, n); Interlocked.Exchange(ref lastOutTicks, DateTime.UtcNow.Ticks); } } catch { }
          lock (gate) { if (stimClient == ns) stimClient = null; }
          c.Close();
        }
      });
      st.IsBackground = true; st.Start();
    }
    Console.WriteLine("serialbridge: " + com + " at " + baud + " baud on 127.0.0.1:" + port + (fanOut ? " (fan-out: every client gets every byte)" : ""));

    var reader = new Thread(() => {
      var buf = new byte[65536];
      while (true) {
        int n;
        try { n = dev.Read(buf, 0, buf.Length); } catch (Exception e) { Console.WriteLine("serialbridge: device read failed: " + e.Message); HealthEvent("DEVICE READ FAILED " + e.Message); Environment.Exit(3); return; }
        if (n <= 0) { Console.WriteLine("serialbridge: device closed"); HealthEvent("DEVICE CLOSED"); Environment.Exit(3); return; }
        Interlocked.Add(ref inBytes, n); Interlocked.Exchange(ref lastInTicks, DateTime.UtcNow.Ticks);
        Boots.Feed(port, linesDir, buf, n);   // THE BOOT RECORD (class Boots)
        lock (gate) {
          if (stimMode) {   // THE STIM CHANNEL (header): the Pico's STIM replies, to port + 2 only
            if (stimClient != null) { try { stimClient.Write(buf, 0, n); } catch { stimClient = null; } }
            if (stimClient == null && stimBacklog.Length < (1 << 20)) stimBacklog.Write(buf, 0, n);
            continue;
          }
          if (fanOut) {
            foreach (var cs in clients.ToArray()) { try { cs.Write(buf, 0, n); } catch { clients.Remove(cs); } }
            if (clients.Count == 0 && backlog.Length < (1 << 20)) backlog.Write(buf, 0, n);
          } else {
            if (client != null) {
              try { client.Write(buf, 0, n); } catch { client = null; }
            }
            if (client == null && backlog.Length < (1 << 20)) backlog.Write(buf, 0, n);
          }
        }
      }
    });
    reader.IsBackground = true;
    reader.Start();

    while (fanOut) {   // -FanOut (header): a thread per client, all of them fed by the reader above
      var fc = listener.AcceptTcpClient();
      fc.NoDelay = true;
      var fns = fc.GetStream();
      if (!Who.Seen(fc, port, "fan")) { Who.Refuse(fc); continue; }
      lock (gate) {
        if (clients.Count == 0 && backlog.Length > 0) { try { fns.Write(backlog.GetBuffer(), 0, (int)backlog.Length); } catch { } backlog.SetLength(0); }
        clients.Add(fns);
      }
      var t = new Thread(() => {
        var fb = new byte[65536];
        try {
          int fn;
          while ((fn = fns.Read(fb, 0, fb.Length)) > 0) {
            lock (devGate) { try { dev.Write(fb, 0, fn); } catch { Interlocked.Increment(ref writeFails); throw; } }
            Interlocked.Add(ref outBytes, fn); Interlocked.Exchange(ref lastOutTicks, DateTime.UtcNow.Ticks);
          }
        } catch { }
        lock (gate) { clients.Remove(fns); }
        fc.Close();
      });
      t.IsBackground = true;
      t.Start();
    }
    while (true) {
      var c = listener.AcceptTcpClient();
      c.NoDelay = true;
      var ns = c.GetStream();
      if (!Who.Seen(c, port, "data")) { Who.Refuse(c); continue; }
      lock (gate) {
        if (backlog.Length > 0) { try { ns.Write(backlog.GetBuffer(), 0, (int)backlog.Length); } catch { } backlog.SetLength(0); }
        client = ns;
      }
      var buf = new byte[65536];
      try {
        int n;
        while ((n = ns.Read(buf, 0, buf.Length)) > 0) {
          if (stimMode) { Interlocked.Add(ref stimDropped, n); continue; }   // THE STIM CHANNEL (header): not to the Pico in STIM mode
          try { lock (devGate) { dev.Write(buf, 0, n); } } catch { Interlocked.Increment(ref writeFails); throw; }   // counted, then as before
          Interlocked.Add(ref outBytes, n); Interlocked.Exchange(ref lastOutTicks, DateTime.UtcNow.Ticks);
        }
      } catch { }
      lock (gate) { if (client == ns) client = null; }
      c.Close();
    }
  }
}
"@

Add-Type -TypeDefinition $src -ReferencedAssemblies System
$lines = if ($LinesDir) { $LinesDir } else { Join-Path (Split-Path -Parent $PSScriptRoot) 'console-queue\lines' }
[Who]::mode = $Admit; [Who]::dir = $lines; [Who]::qdir = Split-Path -Parent $lines
if ($Admit -eq 'log') { Write-Host "serialbridge: -Admit log - each client's process to $lines\$Port-clients.jsonl" }
[PsxSerialBridge]::Run($Com, $Baud, $Port, $lines, $FanOut.IsPresent)
