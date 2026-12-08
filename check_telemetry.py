import sqlite3
import pandas as pd

# Connect to your local SQLite database file
conn = sqlite3.connect("compost_research.db")

# Write your pure SQL query
query = """
    SELECT * 
    FROM telemetry_logs_cleaned 
    LIMIT 5;
"""

# Execute the query and load results directly into a Pandas DataFrame for clean viewing
df = pd.read_sql(query, conn)

print("--- First 5 Rows from Table ---")
print(df)

# Close the database connection
conn.close()