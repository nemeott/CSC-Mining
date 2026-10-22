# Name: convert_raw2bitstream.py
#
# Function:
#   1. read raw hex data file
#   2. convert hex to bit stream and write into file: bit_stream.txt
#
# Author: Xiao Zhang
# Date: 2019-11-02



import re

file_no = 10

#Step1:

print('Reading raw hex data file...')
print('\n')

f = open('c_array_10.c')


fstr = f.read()
f.close()


# use regular expression to obtain the bytes number in each frame
x = re.findall(r"\[\d+\.?\d*]",fstr)

frame_byte_str = "".join(x)

frame_byte = re.findall(r"\d*",frame_byte_str)

print (frame_byte)
print(len(frame_byte))

f1 = open('hex_10.txt')
bytes = f1.read().split()
f1.close()

print (bytes)
print (len(bytes))
print('\n')

print("Stop here1")

step_index = 0
while '' in frame_byte:
    step_index = step_index + 1
    frame_byte.remove('')
    print(step_index)



print("Stop here2")

#Step2:
print('Convert hex to bit stream...')
print('\n')

frame =[]

byte_index = 0
for index in range(len(frame_byte)):
    string = ''
    byte_index += int(frame_byte[index])
    for i in range(int(frame_byte[index])):
        try:
            tem_bin_str = (bin(int(bytes[byte_index+i],16))).lstrip('0b').rjust(8,'0')
            string += tem_bin_str

            # print ((bin(int(bytes[index],16))).lstrip('0b').rjust(8,'0'))

        except:
            pass
    frame.insert(index,string)
    # print(string)


file_name = 'bit_stream_' + str(file_no)

with open("%s.txt" % file_name, "w") as f:
    for i in range(len(frame)):
        f.write(frame[i])
        f.write('\n')

print('The bit stream has been written into file: bit_pattern.txt')
print('\n')

# Step3:
print('Discover the bit pattern from bit streams...')
print('\n')

