"""Load eval result JSONs and plot per-model success rate and request counts."""

import json
from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd

RESULTS_DIR = Path(__file__).resolve().parent / "results"
PREFIX = "llama:"
QUANT = {
    "qwen3_5-0_8b": "Q8_0",
    "qwen2_5-0_5b": "Q8_0",
    "llama3_2-1b": "Q4_K_M",
    "granite3_1-1b": "Q5_K_M",
    "falcon3-1b": "Q4_K_M",
}


def load_results(results_dir: Path) -> pd.DataFrame:
    """Read every eval JSON in results_dir and return one row per model."""
    rows = []
    for path in sorted(results_dir.glob(f"{PREFIX}*.json")):
        try:
            stats = json.loads(path.read_text())["results"]["stats"]
        except (OSError, json.JSONDecodeError, KeyError) as error:
            raise RuntimeError(f"cannot read eval stats from {path}") from error
        name = path.stem.removeprefix(PREFIX)
        if name not in QUANT:
            raise ValueError(f"no quantization known for model: {name}")
        rows.append(
            {
                "model": f"{name} ({QUANT[name]})",
                "successes": stats["successes"],
                "failures": stats["failures"],
                "numRequests": stats["tokenUsage"]["numRequests"],
            }
        )
    df = pd.DataFrame(rows)
    df["success_pct"] = (df["successes"] / df["numRequests"] * 100).where(
        df["numRequests"] > 0, 0.0
    )
    return df


def plot_success_pct(df: pd.DataFrame, out: Path) -> None:
    """Save a bar chart of success percentage per model."""
    ax = df.plot.bar(
        x="model", y="success_pct", legend=False, color="tab:green", rot=0, figsize=(10, 5)
    )
    ax.set_title("Success rate per model")
    ax.set_xlabel("")
    ax.set_ylabel("Success (%)")
    ax.set_ylim(0, 110)
    labels = [f"{value:.1f}%" for value in df["success_pct"]]
    ax.bar_label(ax.containers[0], labels=labels, padding=2)
    ax.figure.tight_layout()
    ax.figure.savefig(out, dpi=200)
    plt.close(ax.figure)


def plot_counts(df: pd.DataFrame, out: Path) -> None:
    """Save grouped bars of successes, failures and requests per model."""
    ax = df.plot.bar(
        x="model",
        y=["successes", "failures", "numRequests"],
        color=["tab:green", "tab:red", "tab:gray"],
        rot=0,
        figsize=(12, 5),
    )
    ax.set_title("Successes, failures and requests per model")
    ax.set_xlabel("")
    ax.set_ylabel("Count")
    ax.set_ylim(0, df["numRequests"].max() * 1.15)
    ax.legend(["Success", "Failure", "Requests"], loc="upper center", ncol=3)
    for container in ax.containers:
        ax.bar_label(container, fontsize=8, padding=1)
    ax.figure.tight_layout()
    ax.figure.savefig(out, dpi=200)
    plt.close(ax.figure)


def main() -> None:
    """Load all eval results, print the table and save both plots."""
    df = load_results(RESULTS_DIR)
    print(df.to_string(index=False))
    plot_success_pct(df, RESULTS_DIR / "plot1.png")
    plot_counts(df, RESULTS_DIR / "plot2.png")


if __name__ == "__main__":
    main()
