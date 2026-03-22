#!/bin/env python3

"""
makeup.py
该脚本用于生成一个测试程序，详情见Readme.md
作者: killuayz
"""
import json
import math


def list_join(l: list, symbol: str) -> str:
    result = ""
    for item in l:
        result += f"{item}{symbol}"
    result = result[:-(len(symbol))]
    return result

class Graph:
    def __init__(self, graph_info_path: str, splited_file_path: str, start_node_idx: int, end_node_idx: int, output_dir: str = "output"):
        self.graph_info_path = graph_info_path
        self.splited_file_path = splited_file_path
        self.start_node_idx = start_node_idx
        self.end_node_idx = end_node_idx
        self.output_dir = output_dir

    def parse(self):
        print("[INFO] Start Parsing Graph Info File...")
        nodes_list = []
        edge_list = []
        with open(self.graph_info_path, "r") as f:
            lines = f.readlines()
            for line in lines:
                splited_line = line.split(" ")
                if len(splited_line) == 1:
                    node_idx = splited_line[0].replace("\n","")
                    if node_idx != "":
                        nodes_list.append(int(node_idx))
                elif len(splited_line) == 2:
                    from_node_idx = splited_line[0].replace("\n","")
                    to_node_idx = splited_line[1].replace("\n","")
                    if from_node_idx != "" and to_node_idx != "":
                        edge_list.append({
                            "from": int(from_node_idx),
                            "to": int(to_node_idx)
                        })
                else:
                    print("FATAL ERROR!")

        print(f"nodes_list : {nodes_list}")
        print(f"edge_list : {edge_list}")
        self.nodes = {}
        for node in nodes_list:
            self.nodes[node] = {}
            self.nodes[node]["edges"] = []

        for edge in edge_list:
            self.nodes[edge['from']]["edges"].append(edge)
        print("[INFO] Parsing Graph Info File Success !")

        print("[INFO] Start Parsing Splited File Info...")
        self.files = []
        with open(self.splited_file_path, "r") as f:
            for line in f.readlines():
                splited_lines = line.replace("\n", "").split(" ")
                splited_lines = list(map(lambda x : int(x), splited_lines))
                self.files.append(splited_lines)

                # 生成文件名
                _file_name = f"Node_{list_join(splited_lines, '_')}"
                h_file_name = f"{_file_name}.h"
                c_file_name = f"{_file_name}.c"
                print(f"h_file_name : {h_file_name}")
                print(f"c_file_name : {c_file_name}")
                for node_file_i in splited_lines:
                    self.nodes[node_file_i]["h_file_name"] = h_file_name
                    self.nodes[node_file_i]["c_file_name"] = c_file_name

        print("self.files : ")
        print(self.files)

        print("self.nodes : ")
        print(json.dumps(self.nodes, sort_keys=True, indent=4))
        print("[INFO] Parsing Splited File Info Success")


    def gen_h_code(self, file_list: list) -> str:

        function_declares = ""
        for node_idx in file_list:
            function_declares += f"void Node_{node_idx}(unsigned int* input, int idx, int input_max_size);\n"

        result = f"""
#ifndef NODE_{list_join(file_list, '_')}_H
#define NODE_{list_join(file_list, '_')}_H
#include<stdio.h>
{function_declares}

#endif
        """

        return result

    def gen_c_code(self, file_list: list) -> str:
        unsigned_int_upper_bound = 4294967295
        unsigned_int_lowwer_bound = 0
        node_function = ""

        for node_idx in file_list:
            edges = self.nodes[node_idx]["edges"]
            if node_idx == self.end_node_idx:
                condition_str = "abort();"
            else:
                condition_str = ""

            for edge_idx in range(len(edges)):
                step = math.floor(unsigned_int_upper_bound / len(edges))
                if edge_idx == 0:
                    condition_str += f"""
    if(input[idx] < {step * (edge_idx + 1)}){{
        Node_{edges[edge_idx]["to"]}(input, ++idx, input_max_size);
    }}        
                    """
                else:
                    condition_str += f"""
    else if(input[idx] < {step * (edge_idx + 1)}){{
        Node_{edges[edge_idx]["to"]}(input, ++idx, input_max_size);
    }}        
                    """
            node_function += f"""

void Node_{node_idx}(unsigned int* input, int idx, int input_max_size){{
    printf(\"[INFO] Enter Node {node_idx}\\n\");
    printf(\"    -> number = %u\\n\", input[idx]);
    if(idx > input_max_size){{
        printf("Meet Max Size, Program exit with code 0.\\n");
        exit(0);
    }}
    {condition_str}
}}

            """

        includes_str = f'#include "{self.nodes[file_list[0]]["h_file_name"]}"\n'
        for node_idx in file_list:
            for edge in self.nodes[node_idx]["edges"]:
                includes_str += f'#include "{self.nodes[edge["to"]]["h_file_name"]}"\n'



        result = f"""
#include<stdlib.h>
{includes_str}
{node_function}
        """
        return result

    def gen_main_c(self) -> str:
        main_c_code = f"""
#include<stdio.h>
#include<stdlib.h>
#include<string.h>
#include "{self.nodes[self.start_node_idx]['h_file_name']}"
int main(int argc, char** argv){{
    printf(\"Start to Execute main()\\n\");
    
    if(argc != 2){{
        printf(\"Usage ./main FILE \\n\");
        exit(0);
    }}
    
    FILE* in = fopen(argv[1], \"rb\");
    if(in == NULL){{
        printf("can't open file %s\\n", argv[1]);
        exit(0);
    }}
    
    fseek(in, 0, SEEK_END);
    int length = ftell(in);
    int malloc_size = (length+1) * sizeof(char);
    int input_size = (int) (length * sizeof(char) / sizeof(unsigned int));
    unsigned int* input = (unsigned int*)malloc(malloc_size);
    memset(input, 0, malloc_size);
    rewind(in);
    fread(input, 1, length, in);
    fclose(in);
    
    Node_{self.start_node_idx}(input, 0, input_size);
}}

        """
        return main_c_code


    def gen_single_code(self, file_list: list):
        if len(file_list) == 0:
            return

        first_node_idx = file_list[0]

        # 构建输出路径
        h_file_path = os.path.join(self.output_dir, self.nodes[first_node_idx]["h_file_name"])
        c_file_path = os.path.join(self.output_dir, self.nodes[first_node_idx]["c_file_name"])

        # 先写.h文件
        with open(h_file_path, "w") as f:
            f.write(self.gen_h_code(file_list))

        # 再写.c文件
        with open(c_file_path, "w") as f:
            f.write(self.gen_c_code(file_list))

    def gen_code(self):
        for file_list in self.files:
            self.gen_single_code(file_list)

        with open(f"{self.output_dir}/main.c", "w") as f:
            f.write(self.gen_main_c())

if __name__ == "__main__":
    import sys
    import os

    # 设置默认输出目录
    DEFAULT_OUTPUT_DIR = "output"

    # 解析命令行参数
    if len(sys.argv) < 4:
        graph_text_path = "./graph_text.txt"
        splited_file_path = "./splited_file.txt"
        output_dir = DEFAULT_OUTPUT_DIR
    else:
        graph_text_path = sys.argv[1]
        splited_file_path = sys.argv[2]
        output_dir = sys.argv[3]

    # 创建输出目录（如果不存在）
    os.makedirs(output_dir, exist_ok=True)

    # 初始化Graph对象时传递输出目录
    graph = Graph(graph_text_path, splited_file_path, 0, 50, output_dir)
    graph.parse()
    graph.gen_code()
