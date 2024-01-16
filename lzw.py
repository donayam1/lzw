import unicodedata


CODE_CLEAR = 256
CODE_EOF = CODE_CLEAR + 1
CODE_FIRST = CODE_EOF +1 
MAX_CODE_WIDTH = 12 
MAX_CODE = 1<<MAX_CODE_WIDTH 


# # Turn a Unicode string to plain ASCII, thanks to
# # https://stackoverflow.com/a/518232/2809427
# def unicodeToAscii(s):
#     return ''.join(
#         c for c in unicodedata.normalize('NFD', s)
#         if unicodedata.category(c) != 'Mn'
#     )

text = open("tests/Taming.txt").read()
# text = unicodeToAscii(text)
table={chr(i):i for i in range(0,256)}
compressed_output_file = open("data3.txt",'wb')
written = [0]


training_lable_output_file = open("timing.txt",'w')
# for c in text:
#    file2.write(c+"\n")
# file2.close()
  

class Context:
  def __init__(self):
    super(Context,self).__init__()    
    self.bitres = 0
    self.bitres_len = 0
    self.out_buff = [] 

'''
  Writes the result from the bit output buffer to the final output buffer
'''
def flush_reservior(context,last=False):
   
  while context.bitres_len >= 8:        
        context.out_buff.append(context.bitres & 0xff)
        context.bitres >>= 8
        context.bitres_len -=8 
  
  if len(context.out_buff) >= 4096: #write every 1kb data to the file 
    written[0] += len(context.out_buff)
    compressed_output_file.write(bytes(context.out_buff))
    context.out_buff.clear()

  if last == True:
    if context.bitres_len > 0:        
      context.out_buff.append(context.bitres & 0xff)
      context.bitres = 0 
      context.bitres_len = 0 
      
    written[0] += len(context.out_buff)
    compressed_output_file.write(bytes(context.out_buff))
    context.out_buff.clear()
    compressed_output_file.close()

'''
  Write the code to the bit reserviour 
'''
def output(code,context):
  context.bitres |= code << context.bitres_len 
  context.bitres_len += 12 

def is_ascii_0_255(string):
  if len(string) > 1:
    return False 
  return all(0 <= ord(char) <= 255 for char in string)

def compress(text):
    curr_text = ""
    curr_code = CODE_FIRST
    parent_code = CODE_EOF
    
    context = Context()

    output(CODE_CLEAR,context) 
    out= ""

    for i,c in enumerate(text):
        training_lable_output_file.write(repr(c)+"\n")        
        
        # out += "<s>"
        curr_text += c  # append the next character to the existing prefix prefix + symbol    
        

        if table.get(curr_text) is not None: # if the current text is in the table, no need to ouput anything yet find a longer text match 
            
            out += "<t>"
            if table[curr_text] <= 255:
              out += repr(curr_text) + f"({table[curr_text]})"  
               
            print(repr(out))            
            out = ""  
                         
            continue
        else:
            out += "<n>"            
            '''
               Here, when the curr_code reaches the max_code_width, 
               we are creating a code max_code_width (4096). However, the following
               logic will detect this and reset the table so this should be ok               
            '''
            table[curr_text] = curr_code #add prefix + symbol to the table 
            parent_code = table.get(curr_text[:-1]) #output code for the prefix 
            # if parent_code == None:
            #   print(f"")
            #   exit(1)
            assert parent_code != None, f"Assertion failed key '{curr_text[:-1]}' not found."
            
            if table[curr_text] <= 255:
              out += repr(curr_text) + f"({table[curr_text]})"
            if parent_code <= 255:
              out += repr(curr_text[:-1]) + f"({parent_code})"

            output(parent_code,context)
            flush_reservior(context)

              
            if curr_code == MAX_CODE:
              out += "<r>"
              output(CODE_CLEAR,context) #reset since we have reached the maximum code size 
              flush_reservior(context)
              table.clear()
              for i in range(0,256):
                table[chr(i)]= i 
              curr_code = CODE_EOF  
              
            curr_code += 1 #the next code to output should be previous code + 1
            curr_text = curr_text[-1]   #make the symbol prefix
             
        print(repr(out))        
        out = ""
              
            
            
    if len(curr_text) > 0:
        output(table.get(curr_text),context)
        flush_reservior(context)
  

    output(CODE_EOF,context)
    flush_reservior(context,last=True)
    

      

compress(text)

# print(written[0]," bytes written to output")