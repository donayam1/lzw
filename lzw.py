CODE_CLEAR = 256
CODE_EOF = CODE_CLEAR + 1
FIRST_CODE = CODE_EOF +1 

text="ABRACADABRA!!!\n"
table={chr(i):i for i in range(0,256)}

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

  if last == True and context.bitres_len > 0:    
    context.out_buff.append(context.bitres & 0xff)
    context.bitres = 0 
    context.bitres_len = 0 

def output(code,context):
  context.bitres |= code << context.bitres_len 
  context.bitres_len += 12 

def compress(text,start_index=0):

    curr_text = ""
    curr_code = FIRST_CODE
    context = Context()

    output(CODE_CLEAR,context) 

    for c in text:
        curr_text += c     
        print("\n",curr_text)
        if curr_text == '!!':
          x = 5
        if table.get(curr_text) is not None:
            continue
        else:
            table[curr_text] = curr_code 
            parent_code = table.get(curr_text[:-1])
            
            output(parent_code,context)
            flush_reservior(context)

            curr_code += 1 
            curr_text = curr_text[-1]      
  
    if len(curr_text) > 0:
        output(table.get(curr_text),context)
        flush_reservior(context)
  

    output(CODE_EOF,context)
    flush_reservior(context,last=True)

    hex_numbers = [hex(num) for num in context.out_buff]
    print(hex_numbers)
  

compress(text)
