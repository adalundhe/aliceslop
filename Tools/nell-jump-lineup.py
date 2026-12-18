"""Compare synchronized jump profiles at their original 60 Hz cadence."""
from pathlib import Path
import argparse
import re
import shutil
import subprocess
import tempfile


root = Path(__file__).resolve().parents[1]
previews = root/'Previews'
saved = root/'AliceSlop'/'Saved'


def airborne(name, route):
    rows = re.findall(r'YARD_COURSE (\d+) (\d+) (\d+) (\d+) ', (saved/(name+'.log')).read_text())
    if len(rows) != 480 or any(row[:3] != (str(i), str(route), '0') for i,row in enumerate(rows)):
        raise ValueError(f'Unexpected input in {name}')
    edges = [i for i in range(1,480) if rows[i-1][3]=='1' and rows[i][3]=='0']
    if len(edges) != 3:
        raise ValueError(f'Expected three jumps in {name}')
    return edges


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--distance',action='store_true',help='Render the same samples against a fixed scale in Blender')
parser.add_argument('--check',action='store_true',help='Inspect one fixed-camera frame per profile')
pair = parser.add_mutually_exclusive_group()
pair.add_argument('--changes',action='store_true',help='Pair the last two station studies by Yard frame')
pair.add_argument('--dash',action='store_true',help='Align running and forward dash jump profiles at takeoff')
args = parser.parse_args()
world = args.distance or args.check
paired = args.changes or args.dash
if world and paired:
    parser.error('--changes and --dash each use two existing root-relative films')
before, length = 46, 144 if args.dash else 126
station = previews/'Nell-Yard-Muscles.mp4'
if args.dash:
    files = [station, previews/'Nell-Yard-Muscle-Dash.mp4']
    edges = [airborne('NellSpringReview', 5)[0], airborne('NellDashJump', 11)[0]]
    labels = ['Running jump', 'Forward dash jump']
    output = previews/'Nell-Dash-vs-Run.mp4'
elif args.changes:
    output = previews/'Nell-Jump-Changes.mp4'
    files = [previews/'Reviews/Previous'/station.name, station]
    labels = ['Previous', 'Revised']
    length = 480
else:
    forward = airborne('NellJumpStarts', 10)[0]
    run, retreat, _ = airborne('NellSpringReview', 5)
    edges = [forward, run, retreat]
    files = [previews/'Nell-Yard-Muscle-Starts.mp4', station]
    output = previews/('Nell-Jump-Travel.mp4' if world else 'Nell-Jump-Directions.mp4')


def specs(path):
    return subprocess.check_output(['ffprobe', '-v', 'error', '-select_streams', 'v:0',
        '-show_entries', 'stream=width,height,r_frame_rate,nb_frames', '-of', 'csv=p=0', str(path)],
        text=True).strip()


if any(specs(p) != '2160,1260,60/1,480' for p in files):
    raise ValueError('Rebuild the two synchronized studies first')
if world:
    lanes = saved/'NellTravel'
    lanes.mkdir(exist_ok=True)
    blender = shutil.which('blender') or '/Applications/Blender.app/Contents/MacOS/Blender'
    for name,shot in [('Starts','--starts'), ('Motion','--station')]:
        subprocess.run([blender,'-t','1','-b',str(root/'Art'/f'Nell-Muscles-{name}.blend'),
                        '--python-exit-code','1','-P',str(root/'Art'/'nell_spring_study.py'),
                        '--',str(lanes),shot,'--distance']+(['--check'] if args.check else []),check=True)
    if args.check:
        print(f'Inspect the three profiles in {lanes}')
        raise SystemExit(0)
    inputs = []
    for i,frame in enumerate((forward,run,retreat)):
        index = frame-before+1
        if not all((lanes/f'lane{i}-{n:04d}.png').is_file() for n in range(index,index+length)):
            raise ValueError(f'Missing distance frames for lane {i}')
        inputs.extend(['-framerate','60','-start_number',str(index),'-i',str(lanes/f'lane{i}-%04d.png')])
    filters = ['[0:v][1:v][2:v]vstack=inputs=3[review]']
    size = '2688,2160'
elif paired:
    # Only the anatomy half of each study, preserving native dimensions
    # and time. Use a single static vector title above both profiles.
    inputs = ['-i',str(files[0]),'-i',str(files[1])]
    filters = []
    for i in range(2):
        start = edges[i]-before if args.dash else 0
        if start < 0 or start+length > 480:
            raise ValueError(f'Incomplete takeoff window in {files[i]}')
        filters.append(f'[{i}:v]trim=start_frame={start}:end_frame={start+length},'
                       f'setpts=PTS-STARTPTS,crop=1080:1260:0:0[c{i}]')
    filters += ['[c0][c1]hstack=inputs=2[pair]',
                '[pair][2:v]overlay=0:0:repeatlast=1,drawbox=x=1079:y=0:w=2:h=ih:color=0x39505d:t=fill[review]']
    size = '2160,1260'
else:
    inputs = ['-i',str(files[0]),'-i',str(files[1])]
    filters = ['[1:v]split=2[run][back]']
    for i,(source,frame) in enumerate(zip(('0:v','run','back'), (forward,run,retreat))):
        start = frame-before
        filters.append(f'[{source}]trim=start_frame={start}:end_frame={start+length},'
                       f'setpts=PTS-STARTPTS,crop=1080:1260:0:0[c{i}]')
    filters.append('[c0][c1][c2]hstack=inputs=3[review]')
    size = '3240,1260'
with tempfile.TemporaryDirectory(dir=previews) as directory:
    temp = Path(directory)/output.name
    if paired:
        title = Path(directory)/'heading.png'
        svg = '<svg xmlns="http://www.w3.org/2000/svg" width="2160" height="124">'
        for x, label, color in [(0,labels[0],'#f4be82'),(1080,labels[1],'#88e0ce')]:
            svg += f'''<g transform="translate({x},0)" font-family="Helvetica Neue, sans-serif">
            <rect width="1080" height="124" fill="#101f2b"/>
            <rect x="68" y="30" width="5" height="64" fill="{color}"/>
            <text x="98" y="56" font-size="32" font-weight="bold" fill="{color}">{label}</text>
            <text x="98" y="92" font-size="22" fill="#c5d6df">Nell   /   Jump study     ·     Yard motion at 60 fps</text>
            </g>'''
        subprocess.run(['rsvg-convert','-o',str(title)],input=(svg+'</svg>').encode(),check=True)
        inputs += ['-framerate','60','-i',str(title)]
    subprocess.run(['ffmpeg','-nostdin','-v','error','-xerror',*inputs,'-frames:v',str(length),
                    '-filter_complex',';'.join(filters),'-map','[review]','-an','-c:v','libx264',
                    '-crf','10','-preset','fast','-pix_fmt','yuv420p','-movflags','+faststart',str(temp)],check=True)
    subprocess.run(['ffmpeg','-nostdin','-v','error','-xerror','-i',str(temp),'-f','null','-'],check=True)
    if specs(temp) != f'{size},60/1,{length}':
        raise ValueError('Unexpected profile timing or dimensions')
    if output.exists():
        archive = previews/'Reviews'/'Previous'
        archive.mkdir(parents=True,exist_ok=True)
        shutil.copy2(output,archive/output.name)
    temp.replace(output)
print(f'{output.name} at 60 fps, '+('aligned by Yard frame' if args.changes else
      f'first airborne frame {before} from {", ".join(map(str,edges))}'))
