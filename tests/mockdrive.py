# A tiny stand-in for the Google sign-in and Drive servers, for tests/cloud.cpp
import http.server,json,hashlib,re,urllib.parse,sys,itertools
FT="application/vnd.google-apps.folder";F={};ids=itertools.count(1);polls=[0];LOG=[]
class H(http.server.BaseHTTPRequestHandler):
    def log_message(s,*a):pass
    def out(s,c,b,raw=False):
        b=b if raw else json.dumps(b,indent=1).encode();s.send_response(c);s.send_header("Content-Length",str(len(b)));s.end_headers();s.wfile.write(b)
    def body(s):return s.rfile.read(int(s.headers.get("Content-Length") or 0))
    def go(s):
        u=urllib.parse.urlparse(s.path);q=urllib.parse.parse_qs(u.query);b=s.body();LOG.append(s.command+" "+u.path)
        if u.path=="/device/code":
            if urllib.parse.parse_qs(b.decode())["scope"][0]!="https://www.googleapis.com/auth/drive.file":return s.out(400,{"error":"invalid_scope"}) # what Google really does
            return s.out(200,{"device_code":"DC/1","user_code":"ABCD-EFGH","verification_url":"https://www.google.com/device","expires_in":1800,"interval":1})
        if u.path=="/token":
            p=urllib.parse.parse_qs(b.decode())
            if p["grant_type"][0]=="refresh_token":return s.out(200 if p["refresh_token"][0]=="R/T" else 400,{"access_token":"AT","expires_in":3599} if p["refresh_token"][0]=="R/T" else {"error":"invalid_grant"})
            polls[0]+=1
            return s.out(428,{"error":"authorization_pending"}) if polls[0]<4 else s.out(200,{"access_token":"AT","expires_in":3599,"refresh_token":"R/T"})
        if u.path=="/revoke":return s.out(200,{})
        if u.path=="/trash":F.clear();return s.out(200,{}) # the player deletes the folder in Drive
        if u.path=="/dump":return s.out(200,{"files":{f["name"]:hashlib.md5(f["d"]).hexdigest()+" "+f["d"][:12].decode("latin1") for f in F.values() if f["d"] is not None},"log":LOG})
        if s.headers.get("Authorization")!="Bearer AT":return s.out(401,{"error":"x"})
        if u.path=="/drive/v3/files" and s.command=="GET":return s.out(200,{"files":[{"id":i,"name":f["name"],"mimeType":FT} if f["d"] is None else {"id":i,"name":f["name"],"mimeType":"application/octet-stream","md5Checksum":hashlib.md5(f["d"]).hexdigest()} for i,f in F.items()]})
        if u.path=="/drive/v3/files" and s.command=="POST":
            j=json.loads(b);d=j.get("mimeType")==FT;assert d or F[j["parents"][0]]["d"] is None;i="id%d"%next(ids);F[i]={"name":j["name"],"d":None if d else b""};return s.out(200,{"id":i})
        i=u.path.split("/")[-1]
        if i not in F:return s.out(404,{})
        if s.command=="PATCH":F[i]["d"]=b;return s.out(200,{"id":i,"md5Checksum":hashlib.md5(b).hexdigest()})
        if s.command=="DELETE":del F[i];s.send_response(204);s.end_headers();return
        return s.out(200,F[i]["d"],True)
    do_GET=do_POST=do_PATCH=do_DELETE=go
http.server.ThreadingHTTPServer(("127.0.0.1",int(sys.argv[1])),H).serve_forever()
