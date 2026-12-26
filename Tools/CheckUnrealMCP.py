"""Read-only discovery check for an open local Unreal Editor and the Codex CLI."""
import json
import subprocess
import urllib.request
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
URL="http://127.0.0.1:8000/mcp"

def check():
    result=subprocess.run(['codex','mcp','get','unreal-mcp','--json'],cwd=ROOT,capture_output=True,text=True,check=True)
    entry=json.loads(result.stdout)
    if not entry['enabled'] or entry['transport']['url']!=URL:
        raise RuntimeError('Check the local unreal-mcp URL in Codex')
    headers={'Content-Type':'application/json','Accept':'application/json, text/event-stream'}
    class LocalOnly(urllib.request.HTTPRedirectHandler):
        def redirect_request(self,*args,**kwargs):
            raise RuntimeError("Unexpected redirect from editor")
    client=urllib.request.build_opener(urllib.request.ProxyHandler({}),LocalOnly)
    def rpc(method,params,seq=None):
        msg={'jsonrpc':'2.0','method':method,'params':params}
        if seq is not None:msg['id']=seq
        request=urllib.request.Request(URL,data=json.dumps(msg).encode(),headers=headers)
        with client.open(request,timeout=20) as response:
            sid=response.headers.get('Mcp-Session-Id')
            if sid:headers['Mcp-Session-Id']=sid
            if seq is None:return
            if response.headers.get_content_type()=='text/event-stream':
                for line in response:
                    if not line.startswith(b'data:'):continue
                    obj=json.loads(line[5:])
                    if obj.get('id')==seq:break
                else:raise RuntimeError('No reply from editor')
            else:obj=json.load(response)
            if obj.get('id')!=seq or 'error' in obj:raise RuntimeError(str(obj.get('error','Incorrect response id')))
            return obj['result']
    info=rpc('initialize',{'protocolVersion':'2025-06-18','capabilities':{},'clientInfo':{'name':'ward-editor-check','version':'1.0'}},1)
    headers['MCP-Protocol-Version']=info['protocolVersion']
    rpc('notifications/initialized',{})
    tools=rpc('tools/list',{},2)['tools']
    if not tools:raise RuntimeError('No tools exposed by Unreal Editor')
    print(json.dumps(dict(endpoint=URL,server=info['serverInfo'],toolCount=len(tools),tools=[t['name'] for t in tools]),indent=2))

if __name__=='__main__':check()
