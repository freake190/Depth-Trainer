# Builds index.html from the real phone page plus sim.js. Run it inside this folder:  python make.py
s=open('../firmware/depth_trainer/app.html').read()
def r(a,b):
    global s
    assert s.count(a)==1,(s.count(a),a); s=s.replace(a,b)
r(',viewport-fit=cover','')
r('<title>Depth Trainer</title>','<title>Depth Trainer demo</title><meta name="claude:search" content="Clickable demo of the Depth Trainer phone app, a dark remote control page for a training device. Pick a player and mode, start a simulated session with live depth, reward and penalty buttons, and browse the rules and connection settings. Nothing is connected or saved.">')
r('<div id="app">\n','<div id="app">\n<p style="background:#2A2F3B;color:#D5DAE4;font-size:13px;text-align:center;padding:6px 12px">Demo with a simulated session. No box is connected.</p>\n')
r('autocomplete="off" autocapitalize','disabled autocomplete="off" autocapitalize')
r('</div><script>\nconst $=','</div><script>\n'+open('sim.js').read()+'</script><script>\nconst $=')
r('listen();ask();\n</script>',"A.update=()=>toast('This is a demo. Updates need the real box');\nlisten();ask();\n</script>")
r('Lost contact with the box, trying again. To stop, hold MIDDLE on the box.','The demo paused for a moment.')
s='<!DOCTYPE html>'+s[len('<!doctype html>'):]
open('index.html','w').write(s)
