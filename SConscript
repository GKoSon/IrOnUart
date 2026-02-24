# RT-Thread building script for bridge
from building import *

cwd = GetCurrentDir()

# 获取源文件
src = Glob('src/*.c')
src += Glob('util/*.c')

# 包含路径
CPPPATH = [cwd + '/inc', cwd + '/util']



# 创建组件组
group = DefineGroup('IrOnUart', src, depend=['PKG_USING_IRUART'], CPPPATH=CPPPATH)

Return('group')
