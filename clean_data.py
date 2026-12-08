import sqlite3
import pandas as pd

# 1. Connect to your local SQLite database
conn = sqlite3.connect("compost_research.db")

print("Loading telemetry data from database...")
df = pd.read_sql("SELECT * FROM telemetry_logs", conn)

# 2. Slice to your final valid experimental run (Rows 278,153 to 670,917)
print("Slicing to the final active test run...")
# Using .iloc with safe bounds checking
df = df.iloc[278153:670918]

# 3. Remove stray header rows (where timestamp equals the header name)
df = df[df["timestamp_ms"].astype(str) != "timestamp_ms"]

# 4. Clean power column: ensure numeric and clamp small negative decimals to 0
if "power_mW" in df.columns:
  df["power_mW"] = pd.to_numeric(df["power_mW"], errors="coerce").fillna(0)
  # Clamp any negative sensor noise/drift decimals to 0
  df.loc[df["power_mW"] < 0, "power_mW"] = 0

# 5. Clear rows where all sensor values are completely 0
sensor_cols = [
    col
    for col in df.columns
    if col not in ["id", "timestamp_ms", "event_datetime"]
]
df = df[~(df[sensor_cols].eq(0).all(axis=1))]

# 6. Save the cleaned dataset into a new, pristine table
cleaned_table_name = "telemetry_logs_cleaned"
df.to_sql(cleaned_table_name, conn, if_exists="replace", index=False)

print(
    f"Success! Cleaned dataset saved to table '{cleaned_table_name}' with"
    f" {len(df)} rows."
)

conn.close()