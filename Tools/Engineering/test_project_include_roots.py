import unittest
import xml.etree.ElementTree as ET

from project_include_roots import check_include_roots


class IncludeRootsTest(unittest.TestCase):
    def test_only_referenced_game_list_counts(self):
        module = '..\\..\\Source\\UESpiritCodex\\'
        roots = [module + folder for folder in ('Private', 'Public')]
        name = 'ClCompile_AdditionalIncludeDirectories'
        project = ET.fromstring(f'''<Project xmlns="urn:msbuild"><PropertyGroup>
            <{name}>{';'.join(roots)}</{name}>
            <{name}_1>{';'.join(roots)}</{name}_1></PropertyGroup><ItemGroup>
            <ClCompile Include="{module}Private\\Game.cpp">
            <AdditionalIncludeDirectories>$({name}_1)</AdditionalIncludeDirectories>
            </ClCompile></ItemGroup></Project>''')
        check_include_roots(project)
        for folder in ('Private', 'Public'):
            with self.subTest(missing=folder):
                project.find('.//{*}' + name + '_1').text = ';'.join(r for r in roots if r != module + folder)
                with self.assertRaisesRegex(SystemExit, f'Missing include root: {folder}'):
                    check_include_roots(project)


if __name__ == '__main__':
    unittest.main()
