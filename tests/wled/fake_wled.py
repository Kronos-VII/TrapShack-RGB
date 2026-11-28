import socket, struct, threading, json, http.server, sys
log = open('/tmp/wled_log.txt', 'w')
def L(*a):
    log.write(' '.join(str(x) for x in a) + '\n'); log.flush()
# --- mDNS responder ---
def name(n):
    out = b''
    for part in n.strip('.').split('.'):
        out += bytes([len(part)]) + part.encode()
    return out + b'\0'
def mdns():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(('', 5353))
    mreq = struct.pack('4sl', socket.inet_aton('224.0.0.251'), socket.INADDR_ANY)
    s.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, mreq)
    while True:
        data, addr = s.recvfrom(4096)
        if b'_wled' in data and (data[2] & 0x80) == 0:
            qid = data[0:2]
            rdata = name('desk._wled._tcp.local')
            ans = name('_wled._tcp.local') + struct.pack('>HHIH', 12, 1, 120, len(rdata)) + rdata
            resp = qid + struct.pack('>HHHHH', 0x8400, 0, 1, 0, 0) + ans
            s.sendto(resp, addr)
            L('mdns-answered', addr)
threading.Thread(target=mdns, daemon=True).start()
# --- DDP sink ---
def ddp():
    u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.bind(('', 4048))
    while True:
        d, a = u.recvfrom(2000); L('ddp', len(d), d[10:13].hex())
threading.Thread(target=ddp, daemon=True).start()
# --- HTTP JSON API ---
EFFECTS = ["Solid","Blink","Breathe","Wipe","Wipe Random","Random Colors","Sweep","Dynamic","Colorloop","Rainbow","Scan","Scan Dual","Fade","Theater","Theater Rainbow","Running","Saw","Twinkle","Dissolve","Dissolve Rnd","Sparkle","Sparkle Dark","Sparkle+","Strobe","Strobe Rainbow","Strobe Mega","Blink Rainbow","Android","Chase","Chase Random","Chase Rainbow","Chase Flash","Chase Flash Rnd","Rainbow Runner","Colorful","Traffic Light","Sweep Random","Chase 2","Aurora","Stream","Scanner","Lighthouse","Fireworks","Rain","Tetrix","Fire Flicker","Gradient","Loading","Rolling Balls","Fairy","Two Dots","Fairytwinkle","Running Dual","RSVD","Chase 3","Tri Wipe","Tri Fade","Lightning","ICU","Multi Comet","Scanner Dual","Stream 2","Oscillate","Pride 2015","Juggle","Palette","Fire 2012","Colorwaves","Bpm","Fill Noise","Noise 1","Noise 2","Noise 3","Noise 4","Colortwinkles","Lake","Meteor","Meteor Smooth","Railway","Ripple","Twinklefox"]
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        if self.path == '/json':
            body = json.dumps({"state":{"on":True,"bri":128,"seg":[{"id":0},{"id":1}]},"info":{"ver":"0.14.4","name":"Desk Strip","mac":"a1b2c3d4e5f6","leds":{"count":60}},"effects":EFFECTS}).encode()
            self.send_response(200); self.send_header('Content-Type','application/json'); self.send_header('Content-Length',str(len(body))); self.end_headers(); self.wfile.write(body)
        else:
            self.send_response(404); self.end_headers()
    def do_POST(self):
        n = int(self.headers.get('Content-Length', 0)); body = self.rfile.read(n).decode()
        L('post', self.path, body)
        out = b'{"success":true}'
        self.send_response(200); self.send_header('Content-Length', str(len(out))); self.end_headers(); self.wfile.write(out)
http.server.ThreadingHTTPServer(('', 80), H).serve_forever()
