/*
convert.cpp
该文件用于数字和二进制文本之间的转换，
其中crash_number.txt是一列数字，
使用该脚本可以将其转为一串二进制，见crash_binary_file.txt

作者：killuayz
*/

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

using namespace std;

void usage() {
  cout << "Usage: ./covert -i <InFile> -o <OutFile> -m <n2b|b2n>" << endl;
}

void print_red(string msg) { cout << "\33[31m" << msg << endl; }

void print_green(string msg) { cout << "\33[32m" << msg << endl; }

void print_blue(string msg) { cout << "\33[34m" << msg << endl; }

string number_2_binary(vector<unsigned int> number_list) {
  string binary_str = "";
  for (vector<unsigned int>::iterator it = number_list.begin();
       it != number_list.end(); it++) {
    unsigned int tmp_number = *it;
    char *tmp_ptr = (char *)&tmp_number;
    // little endian
    binary_str += tmp_ptr[0];
    binary_str += tmp_ptr[1];
    binary_str += tmp_ptr[2];
    binary_str += tmp_ptr[3];
  }
  return binary_str;
}

vector<unsigned int> binary_2_number(string binary_str) {
  vector<unsigned int> result;
  int binary_str_length = binary_str.length();
  binary_str_length = binary_str_length - (binary_str_length % 4);
  for (int i = 0; i < binary_str_length; i += 4) {
    unsigned int tmp_number = 0;
    char *tmp_ptr = (char *)&tmp_number;
    tmp_ptr[0] = binary_str[i + 0];
    tmp_ptr[1] = binary_str[i + 1];
    tmp_ptr[2] = binary_str[i + 2];
    tmp_ptr[3] = binary_str[i + 3];
    result.push_back(tmp_number);
  }

  return result;
}

int main(int argc, char **argv) {
  const char *optstring = "i:o:m:h";
  int o;
  string infile, outfile, mode;
  while ((o = getopt(argc, argv, optstring)) != -1) {
    switch (o) {
    case 'h':
      usage();
      exit(0);
      break;
    case 'i':
      infile = string(optarg);
      break;
    case 'o':
      outfile = string(optarg);
      break;
    case 'm':
      mode = string(optarg);
      break;
    case '?':
      usage();
      break;
    }
  }

  if (infile.empty()) {
    print_red("[ERROR] infile is null");
    return 0;
  }

  if (outfile.empty()) {
    print_red("[ERROR] outfile is null");
    return 0;
  }

  if (mode.empty()) {
    print_red("[ERROR] mode is null");
    return 0;
  }


  if (mode == "n2b") {
    ifstream fin;
    fin.open(infile, ios::in);

    // input numbers
    unsigned int tmp_number;
    vector<unsigned int> numbers;
    while((fin >> tmp_number)){
      // cout<<"[DEBUG] number = "<<tmp_number<<endl;
      numbers.push_back(tmp_number);
    }
    fin.close();

    string binary_str = number_2_binary(numbers);
    // cout<<"[DEBUG] binary_str = "<<binary_str<<endl;
    // cout<<"[DEBUG] binary_str length = "<<binary_str.length()<<endl;

    fstream fout;
    fout.open(outfile, ios::out);
    fout<<binary_str;
    fout.close();
    // cout<<"[DEBUG] finish"<<endl;

  } else if (mode == "b2n") {
    ifstream fin;
    fin.open(infile, ios::binary);
    string buffer;
    fin >>buffer;
    fin.close();
    // cout<<"[DEBUG] buffer = "<<buffer<<endl;
    // cout<<"[DEBUG] buffer length = "<<buffer.length()<<endl;

    vector<unsigned int> numbers = binary_2_number(buffer);
    // for(int i = 0;i <numbers.size();++i){
    //   cout<<"[DEBUG] number = "<<numbers[i]<<endl;
    // }

    ofstream fout;
    fout.open(outfile, ios::out);
    for(vector<unsigned int>::iterator it = numbers.begin(); it != numbers.end(); ++it){
      fout<<*it<<endl;
    }
    fout.close();

  } else {
    print_red("[ERROR] invalid mode! Only n2b or b2n is valid");
    return 0;
  }

  print_green("done!");
  return 0;
}
