#!/usr/bin/env python3
"""Builds one HTML page (images embedded) from the PNGs made by `deskpet capture <folder>`.
usage: python3 make-screens-gallery.py <folder>   -> <folder>/index.html"""
import base64, html, os, sys
d = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser('~/Desktop/DeskPet-Screens')
N = {
 'pet-01-normal':('โหมดสัตว์เลี้ยง: ปกติ','Pet: normal'), 'pet-02-curious':('แตะ 1 ครั้ง: สงสัย มองรอบๆ','1 tap: curious'),
 'pet-03-laugh':('แตะ 3 ครั้ง: หัวเราะ','3 taps: laughing'), 'pet-04-annoyed':('แตะ 5 ครั้ง: หงุดหงิด','5 taps: annoyed'),
 'pet-05-dizzy':('แตะ 7 ครั้ง: มึนงง','7 taps: dizzy'), 'pet-06-petting':('ลูบหัว (แตะค้าง)','Petting (touch & hold)'),
 'pet-07-asleep':('หลับ','Asleep'),
 'claude-01-thinking':('Claude: กำลังคิด','Claude: thinking'), 'claude-02-working':('Claude: กำลังทำงาน','Claude: working'),
 'claude-03-question':('Claude: มีคำถามถึงคุณ','Claude: question for you'), 'claude-04-permission':('Claude: ขออนุญาต','Claude: needs permission'),
 'claude-05-done':('Claude: เสร็จแล้ว','Claude: done'), 'claude-06-on-fire':('Claude: ใช้โควตาเกิน 90%','Claude: on fire (90%+)'),
 'claude-07-maxed-out':('Claude: โควตาเต็ม 100%','Claude: maxed out (100%)'), 'claude-08-usage-screen':('หน้าการใช้งาน Claude (แตะ 3 ครั้ง)','Claude usage screen (3 taps)'),
 'codex-01-thinking':('Codex: กำลังคิด','Codex: thinking'), 'codex-02-working':('Codex: กำลังทำงาน','Codex: working'),
 'codex-03-permission':('Codex: ขออนุญาต','Codex: needs permission'), 'codex-04-done':('Codex: เสร็จแล้ว','Codex: done'),
 'monitor':('โหมดมอนิเตอร์ (แตะ 2 ครั้ง)','Monitor mode (2 taps)'), 'menu-main':('เมนูหลัก (แตะ 4 ครั้ง)','Main menu (4 taps)'),
 'menu-games':('เมนูเกม','Game menu'), 'game-hop':('เกม HOP!','HOP!'), 'game-fly':('เกม FLY!','FLY!'), 'game-stack':('เกม STACK','STACK'),
 'game-quick':('เกม QUICK!','QUICK!'), 'game-fish':('เกม FISH','FISH'), 'focus':('FOCUS จับเวลาทำงาน','Focus timer'),
 'settings':('ตั้งค่า','Settings'), 'break-reminder':('เตือนพัก','Break reminder'), 'volume':('ปรับเสียง (แตะ 6 ครั้ง)','Volume (6 taps)'),
}
G = [('สัตว์เลี้ยง · Pet', 'pet-'), ('Claude Code', 'claude-'), ('Codex CLI', 'codex-'), ('มอนิเตอร์ เมนู เกม · Monitor, menus, games', None)]
have = {f[:-4] for f in os.listdir(d) if f.endswith('.png')}
used, out = set(), []
for title, pre in G:
    files = sorted(f for f in have if f.startswith(pre)) if pre else [f for f in N if f in have and f not in used] + sorted(have - set(N))
    used.update(files)
    cards = ''.join(
        f'<figure><img src="data:image/png;base64,{base64.b64encode(open(os.path.join(d, f + ".png"), "rb").read()).decode()}" '
        f'alt="{html.escape(N.get(f, (f, f))[1])}" width="320" height="172"><figcaption><b>{html.escape(N.get(f, (f, f))[0])}</b>'
        f'<span>{html.escape(N.get(f, (f, f))[1])}</span></figcaption></figure>' for f in files)
    out.append(f'<section><h2>{title}</h2><div class="grid">{cards}</div></section>')
css = '''
:root{--bg:#f4f5f7;--fg:#1b1e23;--muted:#5d6570;--card:#fff;--line:#dfe3e8}
@media (prefers-color-scheme: dark){:root:not([data-theme="light"]){--bg:#111316;--fg:#e9ebee;--muted:#9aa3ad;--card:#1a1d21;--line:#2b3036}}
:root[data-theme="dark"]{--bg:#111316;--fg:#e9ebee;--muted:#9aa3ad;--card:#1a1d21;--line:#2b3036}
body{background:var(--bg);color:var(--fg);font-family:"IBM Plex Sans Thai",system-ui,sans-serif;margin:0;padding:28px 16px 60px}
main{max-width:1100px;margin:auto} h1{margin:0 0 4px;font-size:1.6rem} p.lede{color:var(--muted);margin:0 0 24px}
h2{font-size:1.1rem;margin:32px 0 12px;padding-top:12px;border-top:1px solid var(--line)}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(250px,1fr));gap:14px}
figure{margin:0;background:var(--card);border:1px solid var(--line);border-radius:12px;padding:10px}
img{width:100%;height:auto;display:block;border-radius:6px;image-rendering:pixelated;background:#000}
figcaption{display:grid;margin-top:8px;font-size:.9rem} figcaption span{color:var(--muted);font-size:.8rem}'''
page = ('<!doctype html><html lang="th"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">'
        f'<title>Desk Pet Screens</title><style>{css}</style></head><body><main><h1>หน้าจอ Desk Pet ทุกสถานะ</h1>'
        '<p class="lede">ภาพจากหน้าจอจริงของหุ่น (320×172 พิกเซล) ถ่ายผ่านสาย USB · Real screenshots from the robot</p>'
        + ''.join(out) + '</main></body></html>')
open(os.path.join(d, 'index.html'), 'w', encoding='utf-8').write(page)
print(os.path.join(d, 'index.html'), len(used), 'screens')
