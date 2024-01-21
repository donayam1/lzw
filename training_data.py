import os 
import torch
import torch.nn.functional as F 
from torch.nn.utils.rnn import pad_sequence
import numpy as np 
from torch.utils.data import TensorDataset, DataLoader, RandomSampler

device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
SOS_token = 0
EOS_token = 1

def generate_encoder_vocabulary():
    input = [str(x) for x in range(32,127)]
    input.insert(0,str(10))
    
               
    input_t =["<t>"+x for x in input ]
    input_n=["<n>"+x for x in input]
    input_t.extend(input_n)
  
    input_t.append('<t>')
    input_t.append('<n>')
    input_t.append('<PAD>')
    input_t.insert(0,'<SOS>')
    input_t.insert(1,'<EOS>')

    return input_t 

input_tokens  = generate_encoder_vocabulary()
token_to_index = {token:i for i,token in enumerate(input_tokens)}
index_to_token = {v:k for k,v in token_to_index.items()}

DECODER_VOCABULARY_SIZE = 96+1 #1 is for <SOS>=0
ENCODER_VOCABULARY_SIZE =   len(input_tokens)

def encode(lst):
  contains_all = [(x in token_to_index.keys()) for x in lst] 
  assert torch.all(torch.tensor(contains_all)).item() == True
  lst=[token_to_index[v] for v in lst]
  lst.append(EOS_token)
  return lst 

def encode_label(lst):
  lst = [int(s) for s in lst]
  lst.append(EOS_token)
  return lst

def read_training_log(file_path):
  log = open(file_path).read().strip() #.split("<r>")
  log = log.split("\n")
  return log 

# print(len(read_training_log("output/0_side_channel.txt")))
def read_training_data(dir):
  encoder_data=[]
  decoder_label=[]
  
  files = os.listdir(dir)
  encodeded_files = []
  for file in files:
    if file.endswith("sidechannel.txt"):
      encodeded_files.append(file)
  
  
  for f in encodeded_files:
    num = f.split("_")[0]
    label_file = num + "_label.txt"
    enc = read_training_log(dir+"/"+f)
    lbl = read_training_log(dir+"/"+label_file)
    encoder_data.append(enc)
    decoder_label.append(lbl)
    
  return encoder_data, decoder_label
  



def get_tensors(encoder_data,decoder_label):
  tensors = [torch.tensor(encode(lst),dtype=torch.long) for lst in encoder_data]  
  padding = token_to_index['<PAD>']
  input_tensor = pad_sequence(tensors, batch_first=True,padding_value=padding)
  

  tensors2 = [torch.tensor(encode_label(lst),dtype=torch.long) for lst in decoder_label]  
  target_tensor = pad_sequence(tensors2, batch_first=True,padding_value=padding)
  

  
  return input_tensor,target_tensor


def get_dataloader(batch_size, device="cpu"):
    encoder_data, decoder_label = read_training_data("output")
    input_tensor,target_tensor = get_tensors(encoder_data,decoder_label)  
    
    # input_lang, output_lang, pairs = prepareData('eng', 'fra', True)

    # n = len(pairs)
    # input_ids = np.zeros((n, MAX_LENGTH), dtype=np.int32)
    # target_ids = np.zeros((n, MAX_LENGTH), dtype=np.int32)

    # for idx, (inp, tgt) in enumerate(pairs):
    #     inp_ids = indexesFromSentence(input_lang, inp)
    #     tgt_ids = indexesFromSentence(output_lang, tgt)
    #     inp_ids.append(EOS_token)
    #     tgt_ids.append(EOS_token)
    #     input_ids[idx, :len(inp_ids)] = inp_ids
    #     target_ids[idx, :len(tgt_ids)] = tgt_ids

    train_data = TensorDataset(torch.LongTensor(input_tensor).to(device),
                               torch.LongTensor(target_tensor).to(device))

    train_sampler = RandomSampler(train_data)
    train_dataloader = DataLoader(train_data, sampler=train_sampler, batch_size=batch_size)
    return train_dataloader


train_dataloader = get_dataloader(32)

for input,target in train_dataloader:
  print(input.shape,target.shape)
  break
