-- Per-hotel dates on quotation lines and bookings (the client may take a hotel for part of the event).
-- Run as postgres on an existing database; the new function bodies are then loaded from schema.sql
-- by scripts\migrate-db.ps1.
SET search_path = app, pg_temp;

ALTER TABLE quotation_lines ADD COLUMN IF NOT EXISTS check_in date, ADD COLUMN IF NOT EXISTS check_out date;
UPDATE quotation_lines l SET check_in = e.check_in, check_out = e.check_out
  FROM quotations q JOIN events e ON e.id = q.event_id
 WHERE q.id = l.quotation_id AND (l.check_in IS NULL OR l.check_out IS NULL);
ALTER TABLE quotation_lines ALTER COLUMN check_in SET NOT NULL, ALTER COLUMN check_out SET NOT NULL;
ALTER TABLE quotation_lines DROP CONSTRAINT IF EXISTS quotation_lines_dates_check;
ALTER TABLE quotation_lines ADD CONSTRAINT quotation_lines_dates_check CHECK (check_out > check_in);

ALTER TABLE bookings ADD COLUMN IF NOT EXISTS check_in date, ADD COLUMN IF NOT EXISTS check_out date;
UPDATE bookings b SET check_in = e.check_in, check_out = e.check_out
  FROM events e WHERE e.id = b.event_id AND (b.check_in IS NULL OR b.check_out IS NULL);
ALTER TABLE bookings ALTER COLUMN check_in SET NOT NULL, ALTER COLUMN check_out SET NOT NULL;

DROP FUNCTION IF EXISTS save_quotation(int, int[], int[], numeric[], text);
