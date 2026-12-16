import sys
import os
import subprocess
import argparse
import io
import zipfile

try:
    # https://docs.github.com/en/actions/learn-github-actions/variables
    if os.environ["GITHUB_ACTIONS"].lower() == "true":
        # 不知为何在 Github Actions 中运行时默认编码为 ANSI，并且 print 需刷新流才能正常显示
        for stream in [sys.stdout, sys.stderr]:
            if isinstance(stream, io.TextIOWrapper):
                stream.reconfigure(encoding="utf-8")
except:
    pass

argParser = argparse.ArgumentParser()
argParser.add_argument("--compiler", choices=["MSVC", "clang-cl"], default="MSVC")
argParser.add_argument("--platform", choices=["x64", "ARM64"], default="x64")
argParser.add_argument("--clang-target-march", default="")
argParser.add_argument("--disable-user-build-options", action="store_true")
args = argParser.parse_args()

#####################################################################
#
# 使用 vswhere 查找 msbuild
#
#####################################################################

print("正在查找 msbuild", flush=True)

programFilesX86Path = os.environ["ProgramFiles(x86)"]
vswherePath = programFilesX86Path + "\\Microsoft Visual Studio\\Installer\\vswhere.exe"
if not os.access(vswherePath, os.X_OK):
    raise Exception("未找到 vswhere")

p = subprocess.run(
    f'"{vswherePath}" -latest -requires Microsoft.Component.MSBuild -find MSBuild\\**\\Bin\\MSBuild.exe',
    capture_output=True,
)
msbuildPath = str(p.stdout, encoding="utf-8").splitlines()[0]
if not os.access(msbuildPath, os.X_OK):
    raise Exception("未找到 msbuild")

#####################################################################
#
# 编译
#
#####################################################################

print("正在编译", flush=True)

os.chdir(os.path.dirname(__file__) + "\\..")

p = subprocess.run(
    f'"{msbuildPath}" MagpieExtJXL.slnx -m -t:Rebuild -restore -p:RestorePackagesConfig=true;Configuration=Release;Platform={args.platform};DisablePDB=true;UseClangCL={args.compiler == "clang-cl"};ClangTargetMicroArch={args.clang_target_march};DisableUserBuildOptions={args.disable_user_build_options};OutBaseDir={os.getcwd()}\\publish\\{args.platform}\\'
)
if p.returncode != 0:
    raise Exception("编译失败")

#####################################################################
#
# 创建扩展包
#
#####################################################################

print("正在创建扩展包", flush=True)

os.chdir("publish\\" + args.platform)

with zipfile.ZipFile("magpie-jxl.zip", "w", zipfile.ZIP_DEFLATED) as zipFile:
    zipFile.write("magpie-jxl.dll")
    zipFile.write("..\\..\\magpie-ext.json", "magpie-ext.json")

#####################################################################
#
# 清理不需要的文件
#
#####################################################################

print("正在清理", flush=True)

# 删除文件，忽略错误
def remove_file(file):
    try:
        os.remove(file)
    except:
        pass

for file in os.listdir("."):
    if file != "magpie-jxl.zip":
        remove_file(file)
