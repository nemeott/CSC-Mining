# Function:
# Read the log file and extract the boonus bits into file：bonus bits
# Author: Xiao Zhang
# Date: 2019-10-29

import  sys
class Logger(object):
    def __init__(self, filename = "Default.log"):
        self.terminal = sys.stdout
        self.log = open(filename, "a")
    def write(self, message):
        self.terminal.write(message)
        self.log.write(message)
    def flush(self):
        pass
sys.stdout = Logger("bonus_bit.txt")

f = open('LOG.txt')

done = 0
index = 0
while not done:
    aLine = f.readline()
    if(aLine != ''):
        index = index + 1
        if((index-158)%190 == 0):
            Line = aLine.strip()
            print(Line)
    else:
        done = 1
f.close()

print("Successfully")