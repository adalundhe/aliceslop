"""Refresh frame stepping for the published and archived comparison clips."""
import json
import subprocess
from pathlib import Path
import os

root = Path(__file__).resolve().parents[1] / 'Previews'
def rate(p):
    if not p.exists():
        return None
    value = subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0',
        '-show_entries','stream=r_frame_rate','-of','csv=p=0',str(p)], text=True).strip()
    return {'60/1':60,'24/1':24}[value]

rates={ref:[rate(base/f'Nell-{ref}-Comparison.mp4') for base in [root,root/'Reviews/Previous']]
       for ref in ('Listening','Glove','Strands')}
out=root/f'.rates-{os.getpid()}.js'
out.write_text('window.NELL_RATES = '+json.dumps(rates)+'\n')
out.replace(root/'Nell-Rates.js')
