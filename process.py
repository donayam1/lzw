text = open("data2.txt").read()
items = text

buff = ""
for item in items:
    if item == ' ' or item=='\n':
        print(buff)
        buff = ""
    else:
        buff += item 
