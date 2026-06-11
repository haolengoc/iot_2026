from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse
import csv
import json
import time


HOST = "0.0.0.0"
PORT = 8080
BASE_DIR = Path(__file__).resolve().parent
DATA_DIR = BASE_DIR / "data"
DATA_FILE = DATA_DIR / "metrics.jsonl"


HTML = """<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 Watch Dashboard</title>
  <style>
    :root {
      color-scheme: dark;
      --bg: #101114;
      --panel: #181b20;
      --panel-2: #20242b;
      --text: #f4f7fb;
      --muted: #9ba7b6;
      --line: #303640;
      --green: #45d483;
      --red: #ff6b6b;
      --blue: #69a7ff;
      --yellow: #ffd166;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      min-height: 100vh;
      background: var(--bg);
      color: var(--text);
      font-family: Inter, Segoe UI, Arial, sans-serif;
    }
    header {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 16px;
      padding: 18px 22px;
      border-bottom: 1px solid var(--line);
      background: #14161a;
    }
    h1 {
      margin: 0;
      font-size: 22px;
      font-weight: 700;
    }
    .status {
      display: flex;
      align-items: center;
      gap: 8px;
      color: var(--muted);
      font-size: 14px;
    }
    .dot {
      width: 10px;
      height: 10px;
      border-radius: 50%;
      background: var(--red);
    }
    .dot.online { background: var(--green); }
    main {
      width: min(1120px, calc(100vw - 28px));
      margin: 20px auto 36px;
    }
    .metrics {
      display: grid;
      grid-template-columns: repeat(4, minmax(150px, 1fr));
      gap: 14px;
    }
    .card {
      background: var(--panel);
      border: 1px solid var(--line);
      border-radius: 8px;
      padding: 16px;
    }
    .label {
      color: var(--muted);
      font-size: 13px;
      margin-bottom: 8px;
    }
    .value {
      font-size: 30px;
      font-weight: 750;
      line-height: 1.05;
    }
    .unit {
      color: var(--muted);
      font-size: 14px;
      margin-left: 4px;
    }
    .chart-wrap {
      margin-top: 16px;
      background: var(--panel);
      border: 1px solid var(--line);
      border-radius: 8px;
      padding: 14px;
    }
    canvas {
      display: block;
      width: 100%;
      height: 300px;
      background: var(--panel-2);
      border-radius: 6px;
    }
    .toolbar {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      margin-bottom: 12px;
    }
    .toolbar h2 {
      margin: 0;
      font-size: 16px;
    }
    a, button {
      border: 1px solid var(--line);
      color: var(--text);
      background: var(--panel-2);
      border-radius: 6px;
      padding: 8px 10px;
      text-decoration: none;
      font: inherit;
      cursor: pointer;
    }
    table {
      width: 100%;
      border-collapse: collapse;
      margin-top: 16px;
      background: var(--panel);
      border: 1px solid var(--line);
      border-radius: 8px;
      overflow: hidden;
    }
    th, td {
      padding: 10px 12px;
      border-bottom: 1px solid var(--line);
      text-align: left;
      font-size: 14px;
    }
    th { color: var(--muted); font-weight: 600; }
    tr:last-child td { border-bottom: 0; }
    @media (max-width: 760px) {
      header { align-items: flex-start; flex-direction: column; }
      .metrics { grid-template-columns: repeat(2, minmax(0, 1fr)); }
      .value { font-size: 24px; }
    }
  </style>
</head>
<body>
  <header>
    <h1>ESP32 Watch Dashboard</h1>
    <div class="status"><span id="dot" class="dot"></span><span id="status">Waiting for data</span></div>
  </header>
  <main>
    <section class="metrics">
      <div class="card"><div class="label">Steps</div><div class="value" id="steps">0</div></div>
      <div class="card"><div class="label">Heart rate</div><div class="value"><span id="bpm">0</span><span class="unit">BPM</span></div></div>
      <div class="card"><div class="label">Calories</div><div class="value"><span id="calories">0</span><span class="unit">kcal</span></div></div>
      <div class="card"><div class="label">Distance</div><div class="value"><span id="distance">0.00</span><span class="unit">km</span></div></div>
    </section>
    <section class="chart-wrap">
      <div class="toolbar">
        <h2>Timeline</h2>
        <a href="/api/export.csv">Export CSV</a>
      </div>
      <canvas id="chart" width="1000" height="300"></canvas>
    </section>
    <table>
      <thead><tr><th>Received</th><th>Device time</th><th>Steps</th><th>BPM</th><th>Calories</th><th>Distance</th></tr></thead>
      <tbody id="rows"></tbody>
    </table>
  </main>
  <script>
    const ids = ["steps", "bpm", "calories", "distance"];
    const colors = { steps: "#69a7ff", bpm: "#ff6b6b", calories: "#ffd166", distance: "#45d483" };

    function fmtTime(seconds) {
      if (!seconds) return "-";
      return new Date(seconds * 1000).toLocaleString();
    }

    function scale(values, height) {
      const max = Math.max(1, ...values);
      return v => height - 20 - (v / max) * (height - 40);
    }

    function drawChart(data) {
      const canvas = document.getElementById("chart");
      const ctx = canvas.getContext("2d");
      const w = canvas.width;
      const h = canvas.height;
      ctx.clearRect(0, 0, w, h);
      ctx.fillStyle = "#20242b";
      ctx.fillRect(0, 0, w, h);
      ctx.strokeStyle = "#303640";
      ctx.lineWidth = 1;
      for (let i = 0; i < 5; i++) {
        const y = 20 + i * ((h - 40) / 4);
        ctx.beginPath();
        ctx.moveTo(18, y);
        ctx.lineTo(w - 18, y);
        ctx.stroke();
      }
      if (data.length < 2) return;
      const recent = data.slice(-40);
      ids.forEach(key => {
        const values = recent.map(item => Number(item[key]) || 0);
        const yFor = scale(values, h);
        ctx.strokeStyle = colors[key];
        ctx.lineWidth = 2;
        ctx.beginPath();
        recent.forEach((item, index) => {
          const x = 22 + index * ((w - 44) / Math.max(1, recent.length - 1));
          const y = yFor(Number(item[key]) || 0);
          if (index === 0) ctx.moveTo(x, y);
          else ctx.lineTo(x, y);
        });
        ctx.stroke();
      });
    }

    async function refresh() {
      try {
        const response = await fetch("/api/metrics");
        const data = await response.json();
        const latest = data[data.length - 1];
        const dot = document.getElementById("dot");
        const status = document.getElementById("status");
        if (latest) {
          dot.classList.add("online");
          status.textContent = "Last upload: " + fmtTime(latest.received_at);
          ids.forEach(id => document.getElementById(id).textContent = latest[id] ?? "0");
        } else {
          dot.classList.remove("online");
          status.textContent = "Waiting for data";
        }
        drawChart(data);
        document.getElementById("rows").innerHTML = data.slice(-12).reverse().map(item => `
          <tr>
            <td>${fmtTime(item.received_at)}</td>
            <td>${fmtTime(item.device_time)}</td>
            <td>${item.steps ?? 0}</td>
            <td>${item.bpm ?? 0}</td>
            <td>${item.calories ?? 0}</td>
            <td>${item.distance ?? "0.00"}</td>
          </tr>
        `).join("");
      } catch (error) {
        document.getElementById("dot").classList.remove("online");
        document.getElementById("status").textContent = "Dashboard server not reachable";
      }
    }
    refresh();
    setInterval(refresh, 2000);
  </script>
</body>
</html>
"""


def read_metrics():
    if not DATA_FILE.exists():
        return []
    rows = []
    with DATA_FILE.open("r", encoding="utf-8") as file:
        for line in file:
            line = line.strip()
            if line:
                rows.append(json.loads(line))
    return rows


def append_metric(metric):
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    with DATA_FILE.open("a", encoding="utf-8") as file:
        file.write(json.dumps(metric, separators=(",", ":")) + "\n")


def parse_metric(body, content_type):
    if "application/json" in content_type:
        payload = json.loads(body.decode("utf-8") or "{}")
    else:
        parsed = parse_qs(body.decode("utf-8"))
        payload = {key: values[-1] for key, values in parsed.items()}

    return {
        "received_at": int(time.time()),
        "device_time": int(float(payload.get("device_time", payload.get("timestamp", 0)) or 0)),
        "steps": int(float(payload.get("steps", 0) or 0)),
        "bpm": int(float(payload.get("bpm", payload.get("heart_rate", 0)) or 0)),
        "calories": int(float(payload.get("calories", 0) or 0)),
        "distance": round(float(payload.get("distance", 0) or 0), 2),
    }


class DashboardHandler(BaseHTTPRequestHandler):
    def send_text(self, status, text, content_type="text/plain; charset=utf-8"):
        data = text.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = urlparse(self.path).path
        if path == "/":
            self.send_text(200, HTML, "text/html; charset=utf-8")
        elif path == "/api/metrics":
            self.send_text(200, json.dumps(read_metrics()), "application/json")
        elif path == "/api/latest":
            metrics = read_metrics()
            self.send_text(200, json.dumps(metrics[-1] if metrics else {}), "application/json")
        elif path == "/api/export.csv":
            rows = read_metrics()
            output = []
            header = ["received_at", "device_time", "steps", "bpm", "calories", "distance"]
            output.append(",".join(header))
            for row in rows:
                output.append(",".join(str(row.get(key, "")) for key in header))
            self.send_text(200, "\n".join(output) + "\n", "text/csv; charset=utf-8")
        else:
            self.send_text(404, "Not found")

    def do_POST(self):
        path = urlparse(self.path).path
        if path != "/api/upload":
            self.send_text(404, "Not found")
            return
        length = int(self.headers.get("Content-Length", "0"))
        body = self.rfile.read(length)
        try:
            metric = parse_metric(body, self.headers.get("Content-Type", ""))
            append_metric(metric)
            self.send_text(200, json.dumps({"ok": True, "metric": metric}), "application/json")
        except Exception as exc:
            self.send_text(400, json.dumps({"ok": False, "error": str(exc)}), "application/json")

    def log_message(self, format, *args):
        print("%s - %s" % (self.address_string(), format % args))


if __name__ == "__main__":
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    server = ThreadingHTTPServer((HOST, PORT), DashboardHandler)
    print(f"Dashboard running at http://127.0.0.1:{PORT}")
    print(f"ESP32 upload endpoint: http://<this-pc-ip>:{PORT}/api/upload")
    server.serve_forever()
