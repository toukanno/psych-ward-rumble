"""Offline protocol checks for the read-only discovery tool."""
from contextlib import redirect_stdout
from email.message import Message
from io import BytesIO,StringIO
from types import SimpleNamespace
from unittest import TestCase,main
from unittest.mock import patch
import json
import CheckUnrealMCP as app

class Discovery(TestCase):
    def exercise(self,stream=False,url=app.URL,tools=('inspect',)):
        methods=[]
        def reply(request,timeout):
            payload=json.loads(request.data)
            methods.append(payload['method'])
            self.assertEqual(request.full_url,app.URL)
            if len(methods)>1:
                self.assertEqual(request.get_header('Mcp-session-id'),'local')
            result={'serverInfo':{'name':'fixture'},'protocolVersion':'2025-06-18'} if len(methods)==1 else {'tools':[{'name':t} for t in tools]}
            body=json.dumps({'id':payload.get('id'),'result':result}).encode()
            obj=BytesIO(b'event: message\ndata: '+body+b'\n\n' if stream else body)
            obj.headers=Message()
            obj.headers['Content-Type']='text/event-stream' if stream else 'application/json'
            obj.headers['Mcp-Session-Id']='local'
            return obj
        entry=json.dumps(dict(enabled=True,transport=dict(url=url)))
        output=StringIO()
        with patch.object(app.subprocess,'run',return_value=SimpleNamespace(stdout=entry)),patch.object(app.urllib.request,'build_opener',return_value=SimpleNamespace(open=reply)),redirect_stdout(output):
            app.check()
        self.assertEqual(methods,['initialize','notifications/initialized','tools/list'])
        self.assertEqual(json.loads(output.getvalue())['tools'],list(tools))

    def test_json(self):self.exercise()
    def test_events(self):self.exercise(True)
    def test_no_tools(self):
        with self.assertRaisesRegex(RuntimeError,'No tools'):self.exercise(tools=())
    def test_endpoint(self):
        with self.assertRaisesRegex(RuntimeError,'local'):self.exercise(url='http://example.invalid')

if __name__=='__main__':main()
