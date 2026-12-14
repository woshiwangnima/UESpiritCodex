"""Read-only UE Visual Studio source membership check. Run on Windows."""
from pathlib import Path
import re
import xml.etree.ElementTree as ET

from project_include_roots import check_include_roots

root = Path(__file__).resolve().parents[2]
project = root / 'Intermediate/ProjectFiles/UESpiritCodex.vcxproj'
source = root / 'Source'
expected = {p for p in source.rglob('*') if p.is_file()}
for path in (project, project.with_suffix('.vcxproj.filters')):
    members = {(project.parent / e.attrib['Include']).resolve() for e in ET.parse(path).iter()
               if e.get('Include', '').startswith('..\\..\\Source\\')}
    if members != expected:
        raise SystemExit(f'{path}: missing={expected-members}, stale={members-expected}')
check_include_roots(ET.parse(project).getroot())
for stem in ('UESpiritCodex', 'Automation_UESpiritCodex'):
    legacy = (root / (stem+'.sln')).read_text(encoding='utf-8-sig')
    old = {Path(p) for p in re.findall(r'^Project\(.*? = ".*?", "([^"]+\.(?:csproj|vcxproj))"', legacy, re.M | re.I)}
    new = {Path(e.attrib['Path']) for e in ET.parse(root / (stem+'.slnx')).iter('Project')}
    if not old or old != new or not all((root/p).is_file() for p in new):
        raise SystemExit(f'{stem}: solution membership mismatch or missing project')
    if stem == 'UESpiritCodex' and project.relative_to(root) not in new:
        raise SystemExit('Game project missing')
    print(f'{stem}: {len(new)} projects in both formats')
print(f'{len(expected)} source items in project and filters; both module include roots present')
