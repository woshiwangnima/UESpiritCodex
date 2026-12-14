"""Validate the per-source include lists emitted by UBT for the game module."""
import re


def check_include_roots(project):
    module = '..\\..\\Source\\UESpiritCodex\\'
    properties = {p.tag.split('}')[-1]: p.text or ''
                  for group in project.findall('{*}PropertyGroup') if 'Condition' not in group.attrib
                  for p in group if 'Condition' not in p.attrib}
    lists = {}
    for item in project.findall('{*}ItemGroup/{*}ClCompile'):
        source = item.get('Include', '')
        if source.startswith(module):
            lists.setdefault(item.findtext('{*}AdditionalIncludeDirectories', ''), source)
    if not lists:
        raise SystemExit('No compile items found for UESpiritCodex')
    for value, source in lists.items():
        paths = set()
        for token in value.split(';'):
            ref = re.fullmatch(r'\$\((ClCompile_AdditionalIncludeDirectories(?:_\d+)?)\)', token)
            paths.update(properties.get(ref[1], '').split(';') if ref else [token])
        for folder in ('Private', 'Public'):
            if module + folder not in paths:
                raise SystemExit(f'Missing include root: {folder} ({source})')
