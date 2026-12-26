"""Open the current 5.9 Ward project and verify Codex discovery against its own editor."""
from pathlib import Path
import subprocess,time,json
from EnginePath import find_engine,PROJECT
import CheckUnrealMCP

def listeners():
    data=subprocess.check_output(['netstat.exe','-ano','-p','tcp'])
    result=set()
    for line in data.decode(errors='replace').splitlines():
        fields=line.split()
        if len(fields)==5 and fields[1].endswith(':8000') and fields[2].endswith(':0'):
            result.add(int(fields[-1]))
    return result

def launch():
    ue=find_engine()
    if listeners():
        raise RuntimeError('Port 8000 already belongs to another process. Existing session left intact.')
    root=PROJECT.parent
    subprocess.run(['cmd.exe','/d','/c','Build.cmd'],cwd=root,check=True)
    editor=subprocess.Popen([ue/'Binaries/Win64/UnrealEditor.exe',PROJECT,'-nosplash','-nop4','-ModelContextProtocolStartServer','-ModelContextProtocolPort=8000'],cwd=root)
    print('Ward editor PID',editor.pid,flush=True)
    deadline=time.monotonic()+1200
    last='No Unreal MCP listener yet'
    while time.monotonic()<deadline:
        if editor.poll() is not None:
            raise RuntimeError(f'Editor exited before MCP discovery ({editor.returncode})')
        owners=listeners()
        if owners and owners!={editor.pid}:
            raise RuntimeError('Port 8000 is not owned by this Ward editor')
        if owners:
            try:
                CheckUnrealMCP.check()
                return
            except (OSError,RuntimeError,json.JSONDecodeError) as error:
                last=str(error)
        time.sleep(5)
    raise TimeoutError(last)

if __name__=='__main__':launch()
