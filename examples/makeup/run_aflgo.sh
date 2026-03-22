#! bash

set -euo pipefail

cd /home/killuayz/CCDL/test/makeup
mkdir -p obj-aflgo/temp
export AFLGO=/home/killuayz/aflgo
export SUBJECT=$PWD;
export TMP_DIR=$PWD/obj-aflgo/temp
export CC=$AFLGO/instrument/aflgo-clang
export CXX=$AFLGO/instrument/aflgo-clang++
export LDFLAGS=-lpthread
export CFLAGS="-targets=$TMP_DIR/BBtargets.txt -outdir=$TMP_DIR -flto -g -fuse-ld=gold -Wl,-plugin-opt=save-temps  -fprofile-instr-generate -fcoverage-mapping"

echo -e "Node_0.c:23\n
Node_1_2.c:44\n
Node_45.c:17\n
Node_35.c:17\n
Node_11.c:27\n
Node_48.c:17\n
Node_15.c:22\n
Node_19_36_38_42.c:97\n
Node_19_36_38_42.c:113\n
Node_19_36_38_42.c:61\n
Node_25.c:18\n
Node_50.c:14\n" > $TMP_DIR/BBtargets.txt

python3 $SUBJECT/makeup.py
make all 
cp $SUBJECT/main $SUBJECT/obj-aflgo
cat $TMP_DIR/BBnames.txt | rev | cut -d: -f2- | rev | sort | uniq > $TMP_DIR/BBnames2.txt && mv $TMP_DIR/BBnames2.txt $TMP_DIR/BBnames.txt

cat $TMP_DIR/BBcalls.txt | sort | uniq > $TMP_DIR/BBcalls2.txt && mv $TMP_DIR/BBcalls2.txt $TMP_DIR/BBcalls.txt

$AFLGO/distance/gen_distance_orig.sh $SUBJECT $TMP_DIR $SUBJECT/main
export CFLAGS="-distance=$TMP_DIR/distance.cfg.txt -fprofile-instr-generate -g -fcoverage-mapping"
make clean
make all 
cp $SUBJECT/main $SUBJECT/obj-aflgo
set +e

mkdir $SUBJECT/obj-aflgo/in
echo "1234" > $SUBJECT/obj-aflgo/in/input1.txt
$AFLGO/afl-2.57b/afl-fuzz -m none -z exp -c 45m -i $SUBJECT/obj-aflgo/in -o $SUBJECT/obj-aflgo/out $SUBJECT/obj-aflgo/main @@

