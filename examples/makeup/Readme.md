# 介绍
makeup目录包含了一个测试程序

## 文件介绍
```
./
├── call_graph.png              
├── convert
├── convert.cpp             二进制和数字文本转换程序
├── crash_binary_file.txt   会触发程序crash的二进制输入文件
├── crash_number.txt        会出发程序crash的数字文本文件
├── graph_text.txt          程序调用图的描述文件
├── main
├── makefile                编译生成程序的makefile文件
├── makeup.py               构造生成程序的python脚本
├── Readme.md               
└── splited_file.txt        指名Node文件分布状况的文件
```

## CG图
该程序的CG图如下：
![](./call_graph.png)

## makeup.py
makeup.py是最重要的脚本，它负责合成程序的生成，它接受两个参数（需要到脚本中直接修改）
graph_info_path和splited_file_path，二者分别对应程序调用图的描述文件（如例子：graph_text.txt）和Node的文件分布情况（如例子：splited_file.txt）
该脚本会根据这两个文件生成对应的c程序文件，之后你可以使用`make all`命令来编译得到二进制可执行程序main 

编译后的二进制文件用法如下：
```shell
./main <INPUT_FILE>
```

### graph_text.txt
该文件描述了生成程序的调用关系，可以访问[CS Academy](https://csacademy.com/app/graph_editor/)查看

### splited_file.txt
因为Node之间的调用存在依赖关系，而我们的目标是尽可能生成尽量多的文件，因此我们需要使用该文件指明哪些文件可以单独写到一个文件，而哪些文件必须写到多个文件



## convert.cpp
生成后的代码是根据unsigned int 类型的`input[idx]`的大小来决定走哪条分支，
为了方便我们构造能到达目标Node的样例，可以使用convert.cpp在数字文本文件（如：crash_number.txt）和可以作为main程序输入文件的二进制文件（如：crash_binary_file.txt）之间转换
convert使用方法如下：
```shell
./convert -i <输入文件> -o <输出文件> -m n2b | b2n
```
m为n2b（number to binary）的功能是将输入文件（数字文本）转化为输出文件（二进制文件）
反之b2n（binary to number）的功能是将输入文件（二进制文件）转化成输出文件（数字文本）
