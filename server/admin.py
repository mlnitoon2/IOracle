"""Local-only administrative tools for the reconstructed game."""
from html import escape
from urllib.parse import urlsplit
import hmac
import time
import math
from http.cookies import SimpleCookie, CookieError

DEFAULT_SETTINGS = {"ShowAds":0, "QuestionCost":10, "PercentSpawnCap":100, "LoveFactorDenom":1}

def field(form,key,default=None):
    if key not in form and default is not None:
        return default
    values=form[key]
    if len(values)!=1:
        raise ValueError("Duplicate field")
    return values[0]

def number(form,key,minimum,maximum,default=None):
    value=int(field(form,key,default))
    if not minimum<=value<=maximum:
        raise ValueError("Invalid "+key)
    return value

def create_question(db,text,options,category,kind,hours):
    text=text.strip()
    options=[x.strip() for x in options if x.strip()]
    if not text or len(text)>255 or not 2<=len(options)<=4 or any(len(x)>255 for x in options):
        raise ValueError("Enter a question and 2–4 answers, maximum 255 characters each")
    if len(set(options))!=len(options):
        raise ValueError("Answers must be distinct")
    cursor=db.execute("INSERT INTO questions(text,category,expires,type) VALUES(?,?,?,?)",
                      (text,category,int(time.time())+hours*3600,kind))
    db.executemany("INSERT INTO options VALUES(?,?,?)",[(cursor.lastrowid,i+1,x) for i,x in enumerate(options)])

def local_request(handler):
    port=handler.server.server_port
    return (handler.client_address[0] in ("127.0.0.1","::1") and
            handler.headers.get("Host") in (f"127.0.0.1:{port}",f"localhost:{port}",f"[::1]:{port}"))

def mobile_dispatch(handler,form):
    if not handler.server.mobile_admin_key or not local_request(handler):
        return handler.send_error(403,"Mobile admin disabled or not connected through localhost")
    if handler.command=="POST" and form.get("action")==["login"]:
        try:
            key=field(form,"key","")
            accepted=hmac.compare_digest(key.encode("utf-8"),handler.server.mobile_admin_key.encode("ascii"))
        except (ValueError,UnicodeError):
            accepted=False
        if not accepted:
            return handler.send_error(403,"Invalid mobile admin key")
        handler.send_response(303)
        handler.send_header("Location","/mobile-admin")
        handler.send_header("Set-Cookie","oracle_admin="+handler.server.mobile_admin_session+
                            "; Path=/mobile-admin; HttpOnly; SameSite=Strict")
        handler.send_header("Cache-Control","no-store")
        handler.end_headers()
        return
    try:
        cookies=SimpleCookie(handler.headers.get("Cookie",""))
        session=cookies["oracle_admin"].value if "oracle_admin" in cookies else ""
        accepted=hmac.compare_digest(session.encode("utf-8"),handler.server.mobile_admin_session.encode("ascii"))
    except (CookieError,ValueError,UnicodeError):
        accepted=False
    if not accepted:
        return handler.send_error(403,"Mobile admin login required")
    return dispatch(handler,form,mobile=True)

def dispatch(handler,form,mobile=False):
    if not local_request(handler):
        return handler.send_error(403,"Admin panel is localhost-only")
    route="/mobile-admin" if mobile else "/admin"
    if handler.command=="GET":
        return render(handler,route)
    try:
        if not hmac.compare_digest(field(form,"csrf","").encode("utf-8"),handler.server.admin_token.encode("ascii")):
            return handler.send_error(403,"Invalid form token")
        action=field(form,"action")
        with handler.server.db() as db:
            if action in ("create","approve"):
                category=number(form,"category",0,5,"1")
                kind=number(form,"type",0,1,"0")
                hours=number(form,"hours",1,8760,"24")
                if action=="create":
                    text=field(form,"question")
                    options=[field(form,"a"+str(i),"") for i in range(1,5)]
                else:
                    sid=number(form,"submission",1,2147483647)
                    row=db.execute("SELECT question,a1,a2,a3,a4 FROM submissions WHERE id=?",(sid,)).fetchone()
                    if not row: raise ValueError("Submission not found")
                    text,*options=row
                    db.execute("DELETE FROM submissions WHERE id=?",(sid,))
                create_question(db,text,options,category,kind,hours)
            elif action=="reject":
                db.execute("DELETE FROM submissions WHERE id=?",(number(form,"submission",1,2147483647),))
            elif action in ("close","resolve"):
                qid=number(form,"qid",1,2147483647)
                if not db.execute("SELECT 1 FROM questions WHERE id=?",(qid,)).fetchone():
                    raise ValueError("Question not found")
                now=int(time.time())
                if action=="resolve":
                    aid=number(form,"answer",1,2147483647)
                    if not db.execute("SELECT 1 FROM options WHERE qid=? AND id=?",(qid,aid)).fetchone():
                        raise ValueError("Invalid answer")
                    if db.execute("SELECT 1 FROM answers WHERE qid=?",(qid,)).fetchone():
                        raise ValueError("Question already resolved")
                    source=field(form,"source","Local admin").strip()
                    if len(source)>255: raise ValueError("Source too long")
                    db.execute("INSERT INTO answers VALUES(?,?,?,?)",(qid,aid,now,source))
                db.execute("UPDATE questions SET expires=MIN(expires,?) WHERE id=?",(now,qid))
            elif action=="plant":
                i=number(form,"plant",0,11)
                pop=number(form,"pop",0,1000000)
                rr=number(form,"rr",0,1000000)
                rt=number(form,"rt",1,31536000)
                l,d=float(field(form,"l")),float(field(form,"d"))
                if not all(math.isfinite(v) and 0<=v<=1000000 for v in (l,d)):
                    raise ValueError("Invalid plant value")
                db.execute("UPDATE plantinfo SET pop=?,rr=?,l=?,d=?,rt=? WHERE id=?",(pop,rr,l,d,rt,i))
            elif action in ("reward","master"):
                device=field(form,"device")
                if not db.execute("SELECT 1 FROM players WHERE device=?",(device,)).fetchone():
                    raise ValueError("Player not found")
                if action=="reward":
                    amount=number(form,"amount",1,1000000)
                    message=field(form,"message").strip()
                    if not message or len(message)>255:raise ValueError("Reward message required")
                    db.execute("INSERT INTO rewards(device,amount,message) VALUES(?,?,?)",(device,amount,message))
                elif number(form,"enabled",0,1):
                    db.execute("INSERT OR IGNORE INTO masters VALUES(?)",(device,))
                else:
                    db.execute("DELETE FROM masters WHERE device=?",(device,))
            elif action=="settings":
                for key in DEFAULT_SETTINGS:
                    value=number(form,key,0,1000000)
                    if key=="LoveFactorDenom" and value==0: raise ValueError("Denominator must be positive")
                    if key=="ShowAds" and value not in (0,1): raise ValueError("ShowAds must be 0 or 1")
                    db.execute("INSERT INTO settings VALUES(?,?) ON CONFLICT(name) DO UPDATE SET value=excluded.value",(key,value))
            else:
                raise ValueError("Unknown action")
    except (KeyError,ValueError,OverflowError) as e:
        return handler.send_error(400,str(e))
    handler.send_response(303)
    handler.send_header("Location",route)
    handler.send_header("Cache-Control","no-store")
    handler.end_headers()

def render(handler,route="/admin"):
    def e(value): return escape(str(value),quote=True)
    def form(action,body):
        return f'<form method="post" action="{route}"><input type="hidden" name="csrf" value="{e(handler.server.admin_token)}"><input type="hidden" name="action" value="{action}">{body}</form>'
    def meta():
        return '<div class="fields"><label>Category<select name="category"><option value="0">Sports</option><option value="1" selected>Financial</option><option value="2">Movies</option><option value="3">Weather</option><option value="4">Music</option><option value="5">Pop culture</option></select></label><label>Type<select name="type"><option value="0">Future prediction</option><option value="1">Survey</option></select></label><label>Expires in hours<input name="hours" type="number" value="24" min="1" required></label></div>'
    with handler.server.db() as db:
        stats={table:db.execute("SELECT COUNT(*) FROM "+table).fetchone()[0] for table in ("players","questions","predictions","submissions")}
        settings=dict(DEFAULT_SETTINGS)
        settings.update(dict(db.execute("SELECT name,value FROM settings")))
        questions=[]
        for qid,question,category,expires,kind in db.execute("SELECT * FROM questions ORDER BY id DESC"):
            opts=list(db.execute("SELECT id,text FROM options WHERE qid=? ORDER BY id",(qid,)))
            key=db.execute("SELECT answer,source FROM answers WHERE qid=?",(qid,)).fetchone()
            counts=dict(db.execute("SELECT answer,COUNT(*) FROM predictions WHERE qid=? AND survey=0 GROUP BY answer",(qid,)))
            state="Resolved" if key else ("Open" if expires>time.time() else "Closed")
            labels="".join(f'<li>{e(text)} — {counts.get(aid,0)} predictions</li>' for aid,text in opts)
            selects="".join(f'<option value="{aid}">{e(text)}</option>' for aid,text in opts)
            hidden=f'<input type="hidden" name="qid" value="{qid}">'
            controls=f'<p>Correct answer: {e(dict(opts).get(key[0],key[0]))} · {e(key[1])}</p>' if key else form("resolve",hidden+f'<label>Correct answer<select name="answer">{selects}</select></label><label>Source<input name="source" value="Local admin"></label><button>Close &amp; resolve</button>')+form("close",hidden+'<button class="secondary">Close without answer</button>')
            deadline=time.strftime("%Y-%m-%d %H:%M UTC",time.gmtime(expires))
            questions.append(f'<article><h3>#{qid} {e(question)}</h3><p class="muted">{state} · category {category} · type {kind} · {deadline}</p><ul>{labels}</ul>{controls}</article>')
        submissions=[]
        for sid,question,*options in db.execute("SELECT * FROM submissions ORDER BY id DESC"):
            answers="".join(f"<li>{e(x)}</li>" for x in options if x)
            hidden=f'<input type="hidden" name="submission" value="{sid}">'
            submissions.append(f'<article><h3>{e(question)}</h3><ul>{answers}</ul>'+form("approve",hidden+meta()+"<button>Approve &amp; publish</button>")+form("reject",hidden+'<button class="secondary">Reject</button>')+"</article>")
        players=[]
        for device,name in db.execute("SELECT device,name FROM players ORDER BY name,device"):
            hidden=f'<input type="hidden" name="device" value="{e(device)}">'
            is_master=bool(db.execute("SELECT 1 FROM masters WHERE device=?",(device,)).fetchone())
            rewards=list(db.execute("SELECT amount,message,delivered FROM rewards WHERE device=? ORDER BY id DESC LIMIT 20",(device,)))
            log="".join(f'<li>{amount} rubies — {e(message)} — {"Sent" if delivered else "Queued"}</li>' for amount,message,delivered in rewards)
            players.append(f'<article><h3>{e(name)}</h3><p class="muted">{e(device)} · {"Master" if is_master else "Regular player"}</p>'+
                form("master",hidden+f'<input type="hidden" name="enabled" value="{0 if is_master else 1}"><button class="secondary">{"Remove master" if is_master else "Make master"}</button>')+
                form("reward",hidden+'<div class="fields"><label>Rubies<input name="amount" type="number" min="1" required></label><label>Message<input name="message" maxlength="255" required></label></div><button>Queue reward</button>')+f'<ul>{log}</ul></article>')
        plants=[]
        for i,pop,rr,l,d,rt in db.execute("SELECT * FROM plantinfo ORDER BY id"):
            inputs="".join(f'<label>{k}<input name="{k}" type="number" step="any" min="0" value="{v}" required></label>' for k,v in (("pop",pop),("rr",rr),("l",l),("d",d),("rt",rt)))
            plants.append(f'<article><h3>Plant {i+1} (ID {i})</h3>'+form("plant",f'<input type="hidden" name="plant" value="{i}"><div class="fields">{inputs}</div><button>Save plant</button>')+"</article>")
    cards="".join(f'<div><strong>{count}</strong><span>{name.title()}</span></div>' for name,count in stats.items())
    inputs="".join(f'<label>Answer {i}<input name="a{i}" maxlength="255" {"required" if i<=2 else ""}></label>' for i in range(1,5))
    create=form("create",'<label>Question<input name="question" maxlength="255" required></label><div class="fields">'+inputs+'</div>'+meta()+'<button>Publish question</button>')
    config=form("settings",'<div class="fields">'+"".join(f'<label>{e(k)}<input type="number" name="{e(k)}" value="{int(v)}" min="0" required></label>' for k,v in settings.items() if k in DEFAULT_SETTINGS)+'</div><button>Save settings</button>')
    page=f"""<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>I, Oracle Admin</title><style>
*{{box-sizing:border-box}}body{{font:16px system-ui,sans-serif;background:#111a20;color:#ebf3f0;margin:0}}main{{max-width:1050px;margin:auto;padding:24px}}h1{{margin:0}}h2{{margin-top:32px}}h3{{margin:0 0 6px}}.muted,span{{color:#a4b9bb}}.stats,.fields{{display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:12px}}.stats div,article{{background:#1c2a30;border:1px solid #34464b;border-radius:12px;padding:16px;margin:12px 0}}.stats strong{{display:block;font-size:1.6rem}}label{{display:block;margin:8px 0}}input,select{{display:block;width:100%;padding:9px;margin-top:4px;background:#101b20;color:white;border:1px solid #52666b;border-radius:6px}}button{{background:#83d1aa;color:#10291d;border:0;border-radius:7px;padding:10px 15px;font-weight:650;margin:9px 0;cursor:pointer}}button.secondary{{background:#364b52;color:#eaf3f4}}a{{color:#a4e7bf}}form{{margin:8px 0}}
</style></head><body><main><h1>I, Oracle · Admin</h1><p class="muted">Local server management · localhost only</p><nav><a href="#create">Create question</a> · <a href="#questions">Questions</a> · <a href="#submissions">Submissions</a> · <a href="#settings">Settings</a> · <a href="#players">Players &amp; rewards</a> · <a href="#plants">Plants</a></nav><div class="stats">{cards}</div><h2 id="create">Create a question</h2><article>{create}</article><h2 id="questions">Questions &amp; results</h2>{''.join(questions) or '<p>No questions yet.</p>'}<h2 id="submissions">Player submissions</h2>{''.join(submissions) or '<p>No pending submissions.</p>'}<h2 id="settings">Game settings</h2><article>{config}</article><h2 id="players">Players &amp; rewards</h2>{''.join(players) or '<p>No players yet.</p>'}<h2 id="plants">Plant tuning</h2><p class="muted">Local values, not recovered historical balance.</p>{''.join(plants)}<p class="muted">Category and type values are original protocol IDs. Clients receive changes on refresh.</p></main></body></html>"""
    data=page.encode("utf-8")
    handler.send_response(200)
    handler.send_header("Content-Type","text/html; charset=utf-8")
    handler.send_header("Content-Length",str(len(data)))
    handler.send_header("Cache-Control","no-store")
    handler.send_header("X-Content-Type-Options","nosniff")
    handler.send_header("X-Frame-Options","DENY")
    handler.send_header("Content-Security-Policy","default-src 'none'; style-src 'unsafe-inline'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'")
    handler.end_headers()
    handler.wfile.write(data)
