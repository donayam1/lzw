CODE_CLEAR = 256
CODE_EOF = CODE_CLEAR + 1
CODE_FIRST = CODE_EOF +1 
MAX_CODE_WIDTH = 12 
MAX_CODE = 1<<MAX_CODE_WIDTH 

text = open("tests/lzw.h.txt").read()
table={chr(i):i for i in range(0,256)}
file = open("data3.txt",'wb')
written = [0]

class Context:
  def __init__(self):
    super(Context,self).__init__()    
    self.bitres = 0
    self.bitres_len = 0
    self.out_buff = [] 

'''
  writes the result from the bit output buffer to the final output buffer
'''
def flush_reservior(context,last=False):
   
  while context.bitres_len >= 8:        
        context.out_buff.append(context.bitres & 0xff)
        context.bitres >>= 8
        context.bitres_len -=8 
  
  if len(context.out_buff) >= 4096: #write every 1kb data to the file 
    written[0] += len(context.out_buff)
    file.write(bytes(context.out_buff))
    context.out_buff.clear()

  if last == True:
    if context.bitres_len > 0:        
      context.out_buff.append(context.bitres & 0xff)
      context.bitres = 0 
      context.bitres_len = 0 
      
    written[0] += len(context.out_buff)
    file.write(bytes(context.out_buff))
    context.out_buff.clear()
    file.close()

'''
  Write the code to the bit reserviour 
'''
def output(code,context):
  context.bitres |= code << context.bitres_len 
  context.bitres_len += 12 

def compress(text):
    curr_text = ""
    curr_code = CODE_FIRST
    context = Context()

    output(CODE_CLEAR,context) 

    for i,c in enumerate(text):
        curr_text += c  # append the next character to the existing prefix prefix + symbol    
        # print("\n",curr_text)
        if curr_text == '!!':
          x = 5
        if table.get(curr_text) is not None: # if the current text is in the table, no need to ouput anything yet find a longer text match 
            continue
        else:

            '''
               Here, when the curr_code reaches the max_code_width, 
               we are creating a code max_code_width (4096). However, the next
               logic will detect this and reset the table so this should be ok               
            '''
            table[curr_text] = curr_code #add prefix + symbol to the table 
            parent_code = table.get(curr_text[:-1]) #output code for the prefix 
            # print("outputed",parent_code)
            output(parent_code,context)
            flush_reservior(context)

              
            if curr_code == MAX_CODE:
              # print("About to rest=",parent_code, curr_code)
              output(CODE_CLEAR,context) #reset since we have reached the maximum code size 
              flush_reservior(context)
              table.clear()
              for i in range(0,256):
                table[chr(i)]= i 
              curr_code = CODE_EOF  
              
            curr_code += 1 #the next code to output should be previous code + 1
            curr_text = curr_text[-1]   #make the symbol prefix  
              
            
            
    if len(curr_text) > 0:
        output(table.get(curr_text),context)
        flush_reservior(context)
  

    output(CODE_EOF,context)
    flush_reservior(context,last=True)

    # hex_numbers = [hex(num) for num in context.out_buff]
    # print(hex_numbers)
    # with open("data3.txt",'wb') as file:      
    #   file.write(bytes(context.out_buff))
      

compress(text)
print(written[0]," bytes written to output")