import  pandas as pd
import matplotlib .pyplot as plt
# %matplotlib inline
import seaborn as sns
print("Setup complete")
#
bit_filepath = "bonus_bit.csv"
#
bit_data = pd.read_csv(bit_filepath, index_col="Bitsequence")


plt.figure(figsize=(14,7))

plt.title("Hit numbers")
sns.heatmap(data=bit_data, annot=False)


plt.xlabel("Frames")
plt.savefig("HEAT.png")
plt.show()