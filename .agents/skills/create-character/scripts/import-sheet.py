"""Import an authored vector sheet into a new editable Illustrator document."""
import argparse,json,sys,time
from pathlib import Path
import win32com.client

ROOT=Path(__file__).resolve().parents[4]
sys.path.insert(0,str(ROOT/'temporary-tool'))
from temporary_spaces import TemporarySpaces

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--plan',required=True);parser.add_argument('--space-id',required=True)
args=parser.parse_args()
space,_=TemporarySpaces().read(args.space_id,active_only=True)
plan_path=Path(args.plan).resolve(strict=True)
if not plan_path.is_relative_to(space):raise ValueError('Sheet plan must belong to the active owned space')
plan=json.loads(plan_path.read_text(encoding='utf-8'))
for key in ('svg','output'):
    path=Path(plan[key]).resolve()
    if not path.is_relative_to(space):raise ValueError('Native authoring paths must stay inside the owned space')
if Path(plan['output']).exists():raise ValueError('Preserve the existing native source; choose a new revision')
app=win32com.client.GetActiveObject('Illustrator.Application.29')
start=time.monotonic()
script=(Path(__file__).parent/'import-sheet.jsx').read_text(encoding='utf-8')
result=json.loads(app.DoJavaScript('var sheet='+json.dumps(plan,ensure_ascii=True)+';'+script))
result['seconds']=round(time.monotonic()-start,3)
(plan_path.parent/'native-import.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result))
raise SystemExit(0 if result.get('ok') else 1)
