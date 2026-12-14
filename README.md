# CSC Mining - Setup and Reproduction Guide

This repository contains the code and experiments for Optimal LiFOD CSC Mining. This guide explains how to set up the development environment, run the modulation comparisons, and locate the generated results.

## 1. Prerequisites

A **Linux environment is strongly recommended** for running the code. Ubuntu or Debian distributions are recommended.

You can use one of the following environments:

- A native Linux installation.
- Windows Subsystem for Linux (WSL).
- GitHub Codespaces, as an alternative to running the code locally.

### 1.1. Windows Subsystem for Linux (WSL)

If you are unable to run Linux natively, you can use WSL.

Follow Microsoft's installation instructions:

https://learn.microsoft.com/en-us/windows/wsl/install

**Note:** Hardware virtualization must be enabled in both your operating system and your computer's BIOS/UEFI settings for WSL to work correctly.

After installation, Ubuntu or Debian is recommended.

### 1.2. Docker Desktop

Download and install Docker Desktop:

https://docs.docker.com/desktop/

Open Docker Desktop and ensure that it is running before executing the project commands.

### 1.3. Install Make

The project uses `make` to simplify execution of the experiments.

On Ubuntu/Debian, open a terminal and run:

```bash
sudo apt update
sudo apt install build-essential
```

Alternatively, you can install GNU Make for Windows:

https://gnuwin32.sourceforge.net/packages/make.htm

### 1.4. Clone the Repository

Clone your fork to your local machine and navigate to the project directory:

```bash
git clone https://github.com/nemeott/CSC-Mining.git
cd CSC-Mining/adaptive_vlc_compression
```

## 2. Running the Experiments

Once the repository has been cloned, Linux/WSL is running, Docker Desktop is running, and the required dependencies are installed, you can execute the experiments using the provided Makefile commands.

Make sure you are inside the `adaptive_vlc_compression` directory before running the commands.

### 2.1. Full Modulation Comparison

To display all modulation comparison, execute:

```bash
make compare-modulations
```

**Note:** This command may take a considerable amount of time to complete.

This experiment is also required to generate the data used for plotting and analyzing the results.

The generated results are saved in:

```
adaptive_vlc_compression/
└── compare_results/
    ├── dimming_and_distances_comparison.txt
    └── modulation_comparison.csv
```

The output files include:

- `modulation_comparison.csv` - Results in CSV format.
- `dimming_and_distances_comparison.txt` - Results in a human-readable text format.

**Note:** Running this command overwrites the corresponding results in the `compare_results` directory, including results previously committed to the repository. Save any existing results you want to preserve before running the experiment.

### 2.2. Quick Modulation Comparison

To run a faster comparison, execute:

```bash
make compare
```

The generated results are saved in:

```
adaptive_vlc_compression/
└── results/
    ├── greedy_vs_optimal.txt
    └── greedy_vs_optimal.csv
```

The output files contain:

- `greedy_vs_optimal.txt` - A human-readable summary of the comparison.
- `greedy_vs_optimal.csv` - Results in CSV format for further analysis.

**Note:** The dataset consists of real traffic samples, but the amount of data processed is smaller than in the full modulation comparison to reduce execution time.

### 2.3. Additional Make Commands

Additional commands and experiment options are documented in the README located inside the `adaptive_vlc_compression` directory.

[`adaptive_vlc_compression/README.md`](adaptive_vlc_compression/README.md)

## 3. Alternative: Running Experiments with GitHub Codespaces

If you do not have access to a suitable local Linux environment, you can run the experiments using GitHub Codespaces.

Follow these steps:

1. Fork the repository on GitHub:
   https://github.com/nemeott/CSC-Mining
2. Navigate to your forked repository.
3. Click the green **Code** button near the top of the repository page.
4. Select the **Codespaces** tab from the dropdown menu.
5. Create and open a new Codespace.
6. Once the Codespace has loaded, open a Bash terminal.
7. Navigate to the project directory:

   ```bash
   cd adaptive_vlc_compression
   ```

8. Run the desired Makefile commands:

   ```bash
   make compare
   ```

   or:

   ```bash
   make compare-modulations
   ```

**Note:** GitHub Codespaces may execute the experiments more slowly than a local machine, depending on the allocated computing resources.

## 4. Summary of Commands

| Command                    | Description                                      |
| -------------------------- | ------------------------------------------------ |
| `make compare`             | Runs a quick comparison using a smaller dataset. |
| `make compare-modulations` | Runs the full modulation comparison.             |

## 5. Results and Reproducibility

After running the experiments, check the corresponding output directories:

| Experiment                 | Results directory  | Main output files                                                   |
| -------------------------- | ------------------ | ------------------------------------------------------------------- |
| Quick comparison           | `results/`         | `greedy_vs_proposed.csv`, `greedy_vs_proposed.txt`                  |
| Full modulation comparison | `compare_results/` | `modulation_comparison.csv`, `dimming_and_distances_comparison.txt` |

The CSV files can be used for further analysis and plotting, while the TXT files provide human-readable summaries.
