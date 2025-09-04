# import unicodedata
import random

CODE_CLEAR = 256
CODE_EOF = CODE_CLEAR + 1
CODE_FIRST = CODE_EOF +1 
MAX_CODE_WIDTH = 12 
MAX_CODE = 1<<MAX_CODE_WIDTH 

MIN_OBSERVATION=0 #32
MAX_OBSERVATION=MAX_CODE  #126
# # Turn a Unicode string to plain ASCII, thanks to
# # https://stackoverflow.com/a/518232/2809427
# def unicodeToAscii(s):
#     return ''.join(
#         c for c in unicodedata.normalize('NFD', s)
#         if unicodedata.category(c) != 'Mn'
#     )



# text = unicodeToAscii(text)



def split_text_into_n_parts(text, n):
    # Calculate the length of each part
    part_length = len(text) // n

    # Adjust the last part to contain any remaining characters
    # Ensure we don't miss characters if len(text) is not divisible by n
    parts = [text[i * part_length : (i + 1) * part_length] for i in range(n - 1)]
    parts.append(text[(n - 1) * part_length :])

    return parts


def split_text_into_n_size(text, n):
    # Calculate the length of each part
    part_length = n 
    parts_count = len(text)//part_length

    # Adjust the last part to contain any remaining characters
    # Ensure we don't miss characters if len(text) is not divisible by n
    parts = [text[i * part_length : (i + 1) * part_length] for i in range(parts_count)]
    parts.append(text[(parts_count) * part_length :])

    return parts



class Context:
  def __init__(self):
    super(Context,self).__init__()    
    self.bitres = 0
    self.bitres_len = 0
    self.out_buff = [] 

'''
  Writes the result from the bit output buffer to the final output buffer
'''
def flush_reservior(context,compressed_output_file,last=False):
   
  while context.bitres_len >= 8:        
        context.out_buff.append(context.bitres & 0xff)
        context.bitres >>= 8
        context.bitres_len -=8 
  
  if len(context.out_buff) >= 4096: #write every 1kb data to the file 
    # written[0] += len(context.out_buff)
    compressed_output_file.write(bytes(context.out_buff))
    context.out_buff.clear()

  if last == True:
    if context.bitres_len > 0:        
      context.out_buff.append(context.bitres & 0xff)
      context.bitres = 0 
      context.bitres_len = 0 
      
    # written[0] += len(context.out_buff)
    compressed_output_file.write(bytes(context.out_buff))
    context.out_buff.clear()
    # compressed_output_file.close()

'''
  Write the code to the bit reserviour 
'''
def output(code,context):
  context.bitres |= code << context.bitres_len 
  context.bitres_len += MAX_CODE_WIDTH 

'''
Format the character char to the desired output format
Parameters: 
  char (str): the character to format 
  table(dict): table containing the codes  
retunrs: string of the formated character 
'''
def format_for_output(char,table):
  return str(char) #str(table[char]) #repr(char) #+ f"({table[char]})"


'''
Resets the code table. Clears the code_table dictionary and
fills it with the first 256 charachters and their ascii code  
'''
def reset_code_table(code_table):
  code_table.clear()
  for i in range(0,256):
    code_table[chr(i)]= i 



'''
  Function to log what we expect from side channel mesurement 
  parameters 
    text(str): is the text to output 
    reset (bool): reset the output_buffer 
  returns: Void  
'''
def log_side_channel_messure(text,side_channel_info_output_file,reset=False):
  # if reset == True:
  #   output_buffer.clear()
  # output_buffer.append(text)
  if random.random() <= 1:
    side_channel_info_output_file.write(text)
  else:
    side_channel_info_output_file.write("?\n")

def compress(text,table,compressed_output_file,training_lable_output_file,side_channel_info_output_file):
    curr_text = ""
    curr_code = CODE_FIRST
    parent_code = CODE_EOF
    
    context = Context()

    output(CODE_CLEAR,context) 
    out= ""

    for i,c in enumerate(text):
        training_lable_output_file.write(c+"\n")        
        
        # out += "<s>"
        curr_text += c  # append the next character to the existing prefix prefix + symbol    
        

        if table.get(curr_text) is not None: # if the current text is in the table, no need to ouput anything yet find a longer text match 
            
            # out += "<t>"
            # if table[curr_text] >= MIN_OBSERVATION and table[curr_text] <= MAX_OBSERVATION: #Assume we can observe only the first 126 table entires 
            #   out += format_for_output(curr_text+"\n", table) #repr(curr_text) + f"({table[curr_text]})"  
            
            if table[curr_text]>=MIN_OBSERVATION and table[curr_text] <= MAX_OBSERVATION:
              if len(curr_text) == 1:
                out += format_for_output(curr_text+"\n",table) #repr(curr_text) + f"({table[curr_text]})"
              else:
                out += format_for_output("?"+str(curr_code)+"\n",table) #repr(curr_text) + f"({table[curr_text]})"
            
            # print(out)   
            log_side_channel_messure(out,side_channel_info_output_file)         
            out = ""  
                         
            continue
        else: 
            # out += "<n>"            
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
            
            if table[curr_text]>=MIN_OBSERVATION and table[curr_text] <= MAX_OBSERVATION:
              if len(curr_text) == 1:
                out += format_for_output(curr_text+",",table) #repr(curr_text) + f"({table[curr_text]})"
              else:
                out += format_for_output("?"+str(curr_code)+",",table) #repr(curr_text) + f"({table[curr_text]})"
            if parent_code >= MIN_OBSERVATION and parent_code <= MAX_OBSERVATION:
              if len(curr_text[:-1]) == 1:
                out += format_for_output(curr_text[:-1]+"\n",table) #repr(curr_text[:-1]) + f"({parent_code})"
              else:
                out += format_for_output("?"+str(parent_code)+"\n",table) #repr(curr_text[:-1]) + f"({parent_code})"
                

            output(parent_code,context)
            flush_reservior(context,compressed_output_file)

            
            if curr_code == MAX_CODE:
              out += "<r>"
              output(CODE_CLEAR,context) #reset since we have reached the maximum code size 
              flush_reservior(context,compressed_output_file)
              reset_code_table(table)
              # table.clear()
              # for i in range(0,256):
              #   table[chr(i)]= i 
              curr_code = CODE_EOF  
              
            curr_code += 1 #the next code to output should be previous code + 1
            curr_text = curr_text[-1]   #make the symbol prefix
             
            # print(out) 
            log_side_channel_messure(out,side_channel_info_output_file)       
        out = ""
              
            
            
    if len(curr_text) > 0:
        if table[curr_text]>=MIN_OBSERVATION and table[curr_text] <= MAX_OBSERVATION:
              if len(curr_text) == 1:
                out += format_for_output(curr_text+"\n",table) #repr(curr_text) + f"({table[curr_text]})"
              else:
                out += format_for_output("?"+str(curr_code)+"\n",table) #repr(curr_text) + f"({table[curr_text]})"
                
        output(table.get(curr_text),context)
        
        flush_reservior(context,compressed_output_file)
  

    output(CODE_EOF,context)
    flush_reservior(context,compressed_output_file,last=True)
    

    
    
# compressed_output_file = open("data3.txt",'wb')
# written = [0]


# training_lable_output_file = open("timing.txt",'w')
    
text = open("datasets/amazone_food_reviews/reviews.txt").read()
print(len(text))    
inputs = split_text_into_n_size(text,500)[:1]
print(len(inputs))
# log_size = []
table={}
# output_buffer=[]

for i,input in enumerate(inputs):
  print(i,"_",len(input))
  f_prefix ="datasets/amazone_food_reviews/train_data/"+ str(i)
  compressed_output_file_name = f_prefix + "_compressed.bin"
  training_lable_output_file_name = f_prefix + "_label.txt"
  side_channel_info_output_file_name = f_prefix + "_sidechannel.txt"
  
  compressed_output_file = open(compressed_output_file_name,'wb')
  training_lable_output_file = open(training_lable_output_file_name,'wt')
  side_channel_info_output_file = open(side_channel_info_output_file_name,'wt')
  
  # output_buffer.clear()
  # table.clear()
  # table={chr(i):i for i in range(0,256)}
  reset_code_table(table)
  compress(input,table,compressed_output_file,training_lable_output_file,side_channel_info_output_file)
  
  compressed_output_file.close()
  training_lable_output_file.close()
  side_channel_info_output_file.close()
  
  # fn ="output/"+ str(i)+"_log.txt"
  # with open(fn,'wt') as F:
  #   F.writelines('\n'.join(output_buffer))
  # log_size.append(len(output_buffer))
  
  

# print("Total training data =",len(log_size))
# # print(output_buffer)
# import matplotlib.pyplot as plt 
# plt.hist(log_size, bins=5)
# plt.savefig("size.png")

# print(written[0]," bytes written to output")
