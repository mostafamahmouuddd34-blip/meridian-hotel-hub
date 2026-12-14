-- Meridian Hotel Operations Hub - database schema
-- Run as the PostgreSQL superuser on database "meridian".
-- Security model:
--   * one PostgreSQL login per employee, member of ops_team, sales_team or manager_team
--   * staff only get SELECT (filtered by GRANTs, views and Row Level Security)
--   * every change goes through a SECURITY DEFINER function that checks the caller's team
\set ON_ERROR_STOP on

DO $$
BEGIN
  IF NOT EXISTS (SELECT 1 FROM pg_roles WHERE rolname = 'ops_team')     THEN CREATE ROLE ops_team NOLOGIN;     END IF;
  IF NOT EXISTS (SELECT 1 FROM pg_roles WHERE rolname = 'sales_team')   THEN CREATE ROLE sales_team NOLOGIN;   END IF;
  IF NOT EXISTS (SELECT 1 FROM pg_roles WHERE rolname = 'manager_team') THEN CREATE ROLE manager_team NOLOGIN; END IF;
END $$;

REVOKE ALL ON SCHEMA public FROM PUBLIC;
CREATE SCHEMA app;
REVOKE ALL ON SCHEMA app FROM PUBLIC;
GRANT USAGE ON SCHEMA app TO ops_team, sales_team, manager_team;
SET search_path = app, pg_temp;

-- ------------------------------------------------------------------ tables
CREATE TABLE staff (
  id          serial PRIMARY KEY,
  login_name  text UNIQUE NOT NULL,
  full_name   text NOT NULL,
  email       text NOT NULL DEFAULT '',
  team        text NOT NULL CHECK (team IN ('operations','sales','manager')),
  active      boolean NOT NULL DEFAULT true,
  deleted     boolean NOT NULL DEFAULT false,   -- deleted staff keep their row so past work keeps its name
  created_at  timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE clients (
  id            serial PRIMARY KEY,
  name          text UNIQUE NOT NULL,
  contact_name  text NOT NULL DEFAULT '',
  contact_email text NOT NULL DEFAULT '',
  country       text NOT NULL DEFAULT '',
  payment_days_before_arrival int NOT NULL DEFAULT 30 CHECK (payment_days_before_arrival >= 0),
  created_at    timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE events (
  id               serial PRIMARY KEY,
  client_id        int NOT NULL REFERENCES clients,
  name             text NOT NULL,
  city             text NOT NULL,
  venue            text NOT NULL DEFAULT '',
  check_in         date NOT NULL,
  check_out        date NOT NULL,
  rooms_needed     int  NOT NULL CHECK (rooms_needed > 0),
  room_type        text NOT NULL DEFAULT 'Single',
  star_rating      int  NOT NULL DEFAULT 4 CHECK (star_rating BETWEEN 1 AND 5),
  budget_per_night numeric(10,2) NOT NULL DEFAULT 0 CHECK (budget_per_night >= 0),
  max_distance_km  numeric(6,2)  NOT NULL DEFAULT 5 CHECK (max_distance_km >= 0),
  options_due      date NOT NULL,
  notes            text NOT NULL DEFAULT '',
  status           text NOT NULL DEFAULT 'sent'
                   CHECK (status IN ('sent','options_submitted','quoted','deal_confirmed','booked','cancelled')),
  ops_assignee     int REFERENCES staff,
  sales_assignee   int REFERENCES staff,
  created_by       int NOT NULL REFERENCES staff,
  created_at       timestamptz NOT NULL DEFAULT now(),
  submitted_at     timestamptz,
  submitted_by     int REFERENCES staff,
  confirmed_at     timestamptz,
  CHECK (check_out > check_in)
);

CREATE TABLE hotel_options (
  id                  serial PRIMARY KEY,
  event_id            int NOT NULL REFERENCES events ON DELETE CASCADE,
  hotel_name          text NOT NULL CHECK (length(trim(hotel_name)) > 0),
  stars               int  NOT NULL DEFAULT 4 CHECK (stars BETWEEN 1 AND 5),
  distance_km         numeric(6,2) NOT NULL DEFAULT 0 CHECK (distance_km >= 0),
  room_type           text NOT NULL DEFAULT '',
  board               text NOT NULL DEFAULT 'BB' CHECK (board IN ('RO','BB','HB','FB')),
  net_rate            numeric(10,2) NOT NULL CHECK (net_rate >= 0),
  rooms_available     int  NOT NULL DEFAULT 0 CHECK (rooms_available >= 0),
  rate_valid_until    date,
  gtbeds_ref          text NOT NULL DEFAULT '',
  cancellation_policy text NOT NULL DEFAULT '',
  submitted           boolean NOT NULL DEFAULT false,
  created_by          int REFERENCES staff,
  created_at          timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE option_files (
  id          serial PRIMARY KEY,
  event_id    int NOT NULL REFERENCES events ON DELETE CASCADE,
  file_name   text NOT NULL,
  content     bytea NOT NULL,
  uploaded_by int REFERENCES staff,
  uploaded_at timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE quotations (
  id          serial PRIMARY KEY,
  event_id    int NOT NULL REFERENCES events ON DELETE CASCADE,
  status      text NOT NULL DEFAULT 'draft' CHECK (status IN ('draft','sent','accepted','superseded')),
  notes       text NOT NULL DEFAULT '',
  created_by  int REFERENCES staff,
  created_at  timestamptz NOT NULL DEFAULT now(),
  sent_at     timestamptz,
  accepted_at timestamptz
);

CREATE TABLE quotation_lines (
  id           serial PRIMARY KEY,
  quotation_id int NOT NULL REFERENCES quotations ON DELETE CASCADE,
  option_id    int NOT NULL REFERENCES hotel_options,
  rooms        int NOT NULL CHECK (rooms > 0),
  markup_pct   numeric(6,2)  NOT NULL CHECK (markup_pct >= 0),
  net_rate     numeric(10,2) NOT NULL,
  client_rate  numeric(10,2) NOT NULL,
  -- the client may take a hotel for only part of the event; filled from the event when not given
  check_in     date NOT NULL,
  check_out    date NOT NULL,
  CHECK (check_out > check_in)
);

CREATE TABLE bookings (
  id                 serial PRIMARY KEY,
  event_id           int NOT NULL REFERENCES events ON DELETE CASCADE,
  quotation_line_id  int REFERENCES quotation_lines,
  option_id          int REFERENCES hotel_options,
  hotel_name         text NOT NULL,
  room_type          text NOT NULL DEFAULT '',
  rooms              int  NOT NULL CHECK (rooms > 0),
  quoted_net         numeric(10,2) NOT NULL,
  check_in           date NOT NULL,
  check_out          date NOT NULL,
  status             text NOT NULL DEFAULT 'to_book' CHECK (status IN ('to_book','confirmed','failed','cancelled')),
  gtbeds_booking_ref text NOT NULL DEFAULT '',
  hotel_confirmation text NOT NULL DEFAULT '',
  booked_net         numeric(10,2),
  free_cancel_until  date,
  gtbeds_pay_by      date,
  guest_names        text NOT NULL DEFAULT '',
  note               text NOT NULL DEFAULT '',
  recorded_by        int REFERENCES staff,
  recorded_at        timestamptz
);

CREATE TABLE invoices (
  id           serial PRIMARY KEY,
  event_id     int UNIQUE NOT NULL REFERENCES events ON DELETE CASCADE,
  quotation_id int NOT NULL REFERENCES quotations,
  amount       numeric(12,2) NOT NULL,
  due_date     date NOT NULL,
  issued_at    timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE payments (
  id          serial PRIMARY KEY,
  direction   text NOT NULL CHECK (direction IN ('from_client','to_gtbeds')),
  event_id    int NOT NULL REFERENCES events ON DELETE CASCADE,
  booking_id  int REFERENCES bookings,
  amount      numeric(12,2) NOT NULL CHECK (amount > 0),
  paid_on     date NOT NULL DEFAULT current_date,
  method      text NOT NULL DEFAULT '',
  reference   text NOT NULL DEFAULT '',
  recorded_by int REFERENCES staff,
  recorded_at timestamptz NOT NULL DEFAULT now()
);

-- Written by every action. Summaries never contain selling prices or profit.
CREATE TABLE activity_log (
  id       bigserial PRIMARY KEY,
  staff_id int REFERENCES staff,
  team     text NOT NULL,
  kind     text NOT NULL,
  event_id int REFERENCES events ON DELETE SET NULL,
  summary  text NOT NULL,
  is_task  boolean NOT NULL DEFAULT false,
  at       timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX activity_log_staff_at ON activity_log (staff_id, at);
CREATE INDEX hotel_options_event ON hotel_options (event_id);
CREATE INDEX bookings_event ON bookings (event_id);

-- Hotel lines and bookings take the event's dates unless other dates are given.
CREATE FUNCTION fill_line_dates() RETURNS trigger
LANGUAGE plpgsql SET search_path = app, pg_temp AS $$
DECLARE ci date; co date;
BEGIN
  IF NEW.check_in IS NULL OR NEW.check_out IS NULL THEN
    IF TG_TABLE_NAME = 'quotation_lines' THEN
      SELECT e.check_in, e.check_out INTO ci, co FROM quotations q JOIN events e ON e.id = q.event_id WHERE q.id = NEW.quotation_id;
    ELSE
      SELECT e.check_in, e.check_out INTO ci, co FROM events e WHERE e.id = NEW.event_id;
    END IF;
    NEW.check_in := coalesce(NEW.check_in, ci);
    NEW.check_out := coalesce(NEW.check_out, co);
  END IF;
  RETURN NEW;
END $$;
CREATE TRIGGER quotation_lines_dates BEFORE INSERT ON quotation_lines FOR EACH ROW EXECUTE FUNCTION fill_line_dates();
CREATE TRIGGER bookings_dates BEFORE INSERT ON bookings FOR EACH ROW EXECUTE FUNCTION fill_line_dates();

-- ------------------------------------------------------------------ read access
GRANT SELECT ON staff, clients, events, activity_log TO ops_team, sales_team, manager_team;
GRANT SELECT ON hotel_options TO ops_team, sales_team, manager_team;
GRANT SELECT ON option_files, bookings TO ops_team, manager_team;
GRANT SELECT ON quotations, quotation_lines TO sales_team, manager_team;
GRANT SELECT ON invoices, payments TO manager_team;

-- Sales only sees an event after Operations submits its options.
ALTER TABLE events ENABLE ROW LEVEL SECURITY;
CREATE POLICY events_ops   ON events FOR SELECT TO ops_team, manager_team USING (true);
CREATE POLICY events_sales ON events FOR SELECT TO sales_team USING (submitted_at IS NOT NULL);

-- Sales only sees submitted hotel options.
ALTER TABLE hotel_options ENABLE ROW LEVEL SECURITY;
CREATE POLICY options_ops   ON hotel_options FOR SELECT TO ops_team, manager_team USING (true);
CREATE POLICY options_sales ON hotel_options FOR SELECT TO sales_team USING (submitted);

-- Sales may see whether a hotel could be booked, never what it cost.
CREATE VIEW v_booking_status WITH (security_barrier) AS
  SELECT id, event_id, option_id, hotel_name, room_type, rooms, status, note
  FROM bookings;
GRANT SELECT ON v_booking_status TO sales_team, manager_team;

-- ------------------------------------------------------------------ helpers
CREATE FUNCTION my_team() RETURNS text
LANGUAGE sql STABLE SECURITY DEFINER SET search_path = app, pg_temp AS $$
  SELECT CASE
    WHEN pg_has_role(session_user, 'manager_team', 'MEMBER') THEN 'manager'
    WHEN pg_has_role(session_user, 'ops_team', 'MEMBER')     THEN 'operations'
    WHEN pg_has_role(session_user, 'sales_team', 'MEMBER')   THEN 'sales'
  END
$$;

CREATE FUNCTION me() RETURNS int
LANGUAGE sql STABLE SECURITY DEFINER SET search_path = app, pg_temp AS $$
  SELECT id FROM staff WHERE login_name = session_user AND active
$$;

-- Raises unless the caller is active staff in one of the given teams. Returns their staff id.
CREATE FUNCTION require_team(VARIADIC teams text[]) RETURNS int
LANGUAGE plpgsql STABLE SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE t text := my_team(); s int := me();
BEGIN
  IF s IS NULL THEN
    RAISE EXCEPTION 'Your account is not an active staff member.' USING ERRCODE = '42501';
  END IF;
  IF t IS NULL OR NOT (t = ANY (teams)) THEN
    RAISE EXCEPTION 'Permission denied: your role cannot do this.' USING ERRCODE = '42501';
  END IF;
  RETURN s;
END $$;

CREATE FUNCTION log_activity(p_kind text, p_event int, p_summary text, p_task boolean) RETURNS void
LANGUAGE sql SECURITY DEFINER SET search_path = app, pg_temp AS $$
  INSERT INTO activity_log (staff_id, team, kind, event_id, summary, is_task)
  VALUES (me(), coalesce(my_team(), 'manager'), p_kind, p_event, p_summary, p_task)
$$;

CREATE FUNCTION event_nights(p_event int) RETURNS int
LANGUAGE sql STABLE SECURITY DEFINER SET search_path = app, pg_temp AS $$
  SELECT (check_out - check_in) FROM events WHERE id = p_event
$$;

-- ------------------------------------------------------------------ Manager: events
CREATE FUNCTION send_event(
  p_client text, p_name text, p_city text, p_venue text,
  p_check_in date, p_check_out date, p_rooms int, p_room_type text, p_stars int,
  p_budget numeric, p_max_km numeric, p_options_due date, p_notes text,
  p_ops_assignee int, p_sales_assignee int) RETURNS int
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE s int := require_team('manager'); c int; e int;
BEGIN
  IF coalesce(trim(p_client), '') = '' OR coalesce(trim(p_name), '') = '' OR coalesce(trim(p_city), '') = '' THEN
    RAISE EXCEPTION 'Client, event name and city are required.';
  END IF;
  INSERT INTO clients (name) VALUES (trim(p_client)) ON CONFLICT (name) DO NOTHING;
  SELECT id INTO c FROM clients WHERE name = trim(p_client);
  INSERT INTO events (client_id, name, city, venue, check_in, check_out, rooms_needed, room_type,
                      star_rating, budget_per_night, max_distance_km, options_due, notes,
                      ops_assignee, sales_assignee, created_by)
  VALUES (c, trim(p_name), trim(p_city), coalesce(p_venue, ''), p_check_in, p_check_out, p_rooms,
          coalesce(p_room_type, 'Single'), p_stars, coalesce(p_budget, 0), coalesce(p_max_km, 5),
          p_options_due, coalesce(p_notes, ''), p_ops_assignee, p_sales_assignee, s)
  RETURNING id INTO e;
  PERFORM log_activity('event_sent', e, format('Sent %s to Operations, %s rooms', trim(p_name), p_rooms), true);
  RETURN e;
END $$;

CREATE FUNCTION cancel_event(p_event int, p_reason text) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE n text;
BEGIN
  PERFORM require_team('manager');
  UPDATE events SET status = 'cancelled' WHERE id = p_event AND status <> 'cancelled' RETURNING name INTO n;
  IF n IS NULL THEN RAISE EXCEPTION 'Event not found or already cancelled.'; END IF;
  UPDATE bookings SET status = 'cancelled' WHERE event_id = p_event AND status = 'to_book';
  PERFORM log_activity('event_cancelled', p_event, format('Cancelled %s: %s', n, coalesce(p_reason, '')), false);
END $$;

-- ------------------------------------------------------------------ Operations: hotel options
CREATE FUNCTION add_option(
  p_event int, p_hotel text, p_stars int, p_km numeric, p_room text, p_board text,
  p_net numeric, p_rooms int, p_valid date, p_ref text, p_cancel text) RETURNS int
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE s int := require_team('operations', 'manager'); o int; st text;
BEGIN
  SELECT status INTO st FROM events WHERE id = p_event;
  IF st IS NULL THEN RAISE EXCEPTION 'Event not found.'; END IF;
  IF st = 'cancelled' THEN RAISE EXCEPTION 'This event is cancelled.'; END IF;
  INSERT INTO hotel_options (event_id, hotel_name, stars, distance_km, room_type, board, net_rate,
                             rooms_available, rate_valid_until, gtbeds_ref, cancellation_policy, created_by)
  VALUES (p_event, trim(p_hotel), coalesce(p_stars, 4), coalesce(p_km, 0), coalesce(p_room, ''),
          coalesce(nullif(p_board, ''), 'BB'), p_net, coalesce(p_rooms, 0), p_valid,
          coalesce(p_ref, ''), coalesce(p_cancel, ''), s)
  RETURNING id INTO o;
  PERFORM log_activity('option_added', p_event, format('Added hotel option %s', trim(p_hotel)), false);
  RETURN o;
END $$;

CREATE FUNCTION update_option(
  p_id int, p_hotel text, p_stars int, p_km numeric, p_room text, p_board text,
  p_net numeric, p_rooms int, p_valid date, p_ref text, p_cancel text) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE e int;
BEGIN
  PERFORM require_team('operations', 'manager');
  UPDATE hotel_options SET hotel_name = trim(p_hotel), stars = p_stars, distance_km = p_km, room_type = p_room,
         board = p_board, net_rate = p_net, rooms_available = p_rooms, rate_valid_until = p_valid,
         gtbeds_ref = p_ref, cancellation_policy = p_cancel
   WHERE id = p_id AND NOT submitted RETURNING event_id INTO e;
  IF e IS NULL THEN RAISE EXCEPTION 'Only draft options (not yet submitted) can be edited.'; END IF;
  PERFORM log_activity('option_edited', e, format('Edited hotel option %s', trim(p_hotel)), false);
END $$;

CREATE FUNCTION delete_option(p_id int) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE e int; h text;
BEGIN
  PERFORM require_team('operations', 'manager');
  DELETE FROM hotel_options WHERE id = p_id AND NOT submitted RETURNING event_id, hotel_name INTO e, h;
  IF e IS NULL THEN RAISE EXCEPTION 'Only draft options (not yet submitted) can be removed.'; END IF;
  PERFORM log_activity('option_removed', e, format('Removed hotel option %s', h), false);
END $$;

CREATE FUNCTION attach_file(p_event int, p_name text, p_content bytea) RETURNS int
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE s int := require_team('operations', 'manager'); f int;
BEGIN
  IF length(p_content) > 20 * 1024 * 1024 THEN RAISE EXCEPTION 'File is larger than 20 MB.'; END IF;
  INSERT INTO option_files (event_id, file_name, content, uploaded_by) VALUES (p_event, p_name, p_content, s)
  RETURNING id INTO f;
  PERFORM log_activity('file_attached', p_event, format('Attached GTBeds file %s', p_name), false);
  RETURN f;
END $$;

CREATE FUNCTION submit_options(p_event int) RETURNS int
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE s int := require_team('operations', 'manager'); n int; ev events%ROWTYPE;
BEGIN
  SELECT * INTO ev FROM events WHERE id = p_event FOR UPDATE;
  IF ev.id IS NULL THEN RAISE EXCEPTION 'Event not found.'; END IF;
  IF ev.status = 'cancelled' THEN RAISE EXCEPTION 'This event is cancelled.'; END IF;
  UPDATE hotel_options SET submitted = true WHERE event_id = p_event AND NOT submitted;
  GET DIAGNOSTICS n = ROW_COUNT;
  IF n = 0 THEN RAISE EXCEPTION 'Add at least one new hotel option before submitting.'; END IF;
  UPDATE events SET status = CASE WHEN status = 'sent' THEN 'options_submitted' ELSE status END,
                    submitted_at = coalesce(submitted_at, now()),
                    submitted_by = coalesce(submitted_by, s)
   WHERE id = p_event;
  PERFORM log_activity('options_submitted', p_event,
                       format('Submitted %s hotel options for %s to Sales', n, ev.name), true);
  RETURN n;
END $$;

-- ------------------------------------------------------------------ Sales: quotations
CREATE FUNCTION save_quotation(p_event int, p_option_ids int[], p_rooms int[], p_markups numeric[], p_notes text,
                               p_check_ins date[] DEFAULT NULL, p_check_outs date[] DEFAULT NULL)
RETURNS int
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE s int := require_team('sales', 'manager'); q int; i int; opt hotel_options%ROWTYPE; ev events%ROWTYPE;
        ci date; co date;
BEGIN
  SELECT * INTO ev FROM events WHERE id = p_event;
  IF ev.id IS NULL OR ev.submitted_at IS NULL THEN RAISE EXCEPTION 'Event not found or has no submitted options.'; END IF;
  IF ev.status IN ('deal_confirmed', 'booked', 'cancelled') THEN
    RAISE EXCEPTION 'This event already has a confirmed deal or is cancelled.';
  END IF;
  IF coalesce(array_length(p_option_ids, 1), 0) = 0 THEN RAISE EXCEPTION 'Include at least one hotel.'; END IF;
  IF array_length(p_option_ids, 1) <> array_length(p_rooms, 1)
     OR array_length(p_option_ids, 1) <> array_length(p_markups, 1) THEN
    RAISE EXCEPTION 'Quotation lines are incomplete.';
  END IF;
  UPDATE quotations SET status = 'superseded' WHERE event_id = p_event AND status IN ('draft', 'sent');
  INSERT INTO quotations (event_id, notes, created_by) VALUES (p_event, coalesce(p_notes, ''), s) RETURNING id INTO q;
  FOR i IN 1 .. array_length(p_option_ids, 1) LOOP
    SELECT * INTO opt FROM hotel_options WHERE id = p_option_ids[i] AND event_id = p_event AND submitted;
    IF opt.id IS NULL THEN RAISE EXCEPTION 'Hotel option % is not a submitted option of this event.', p_option_ids[i]; END IF;
    IF p_rooms[i] IS NULL OR p_rooms[i] <= 0 THEN RAISE EXCEPTION 'Rooms must be more than zero for %.', opt.hotel_name; END IF;
    IF p_markups[i] IS NULL OR p_markups[i] < 0 THEN RAISE EXCEPTION 'Markup cannot be negative for %.', opt.hotel_name; END IF;
    ci := coalesce(p_check_ins[i], ev.check_in);
    co := coalesce(p_check_outs[i], ev.check_out);
    IF ci < ev.check_in OR co > ev.check_out OR co <= ci THEN
      RAISE EXCEPTION 'Dates for % must be within the event (% to %), with check-out after check-in.',
        opt.hotel_name, to_char(ev.check_in, 'DD Mon YYYY'), to_char(ev.check_out, 'DD Mon YYYY');
    END IF;
    INSERT INTO quotation_lines (quotation_id, option_id, rooms, markup_pct, net_rate, client_rate, check_in, check_out)
    VALUES (q, opt.id, p_rooms[i], p_markups[i], opt.net_rate, round(opt.net_rate * (1 + p_markups[i] / 100), 2), ci, co);
  END LOOP;
  PERFORM log_activity('quote_saved', p_event, format('Saved quotation for %s', ev.name), false);
  RETURN q;
END $$;

CREATE FUNCTION mark_quote_sent(p_quote int) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE e int; n text;
BEGIN
  PERFORM require_team('sales', 'manager');
  UPDATE quotations SET status = 'sent', sent_at = now() WHERE id = p_quote AND status = 'draft' RETURNING event_id INTO e;
  IF e IS NULL THEN RAISE EXCEPTION 'Only a draft quotation can be marked as sent.'; END IF;
  UPDATE events SET status = 'quoted' WHERE id = e AND status = 'options_submitted' RETURNING name INTO n;
  SELECT name INTO n FROM events WHERE id = e;
  PERFORM log_activity('quote_sent', e, format('Sent quotation to the client for %s', n), true);
END $$;

CREATE FUNCTION confirm_deal(p_quote int) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE qt quotations%ROWTYPE; ev events%ROWTYPE; total numeric; due date; pay_days int; first_in date;
BEGIN
  PERFORM require_team('sales', 'manager');
  SELECT * INTO qt FROM quotations WHERE id = p_quote FOR UPDATE;
  IF qt.id IS NULL OR qt.status NOT IN ('draft', 'sent') THEN
    RAISE EXCEPTION 'Only a current (draft or sent) quotation can be confirmed.';
  END IF;
  SELECT * INTO ev FROM events WHERE id = qt.event_id FOR UPDATE;
  IF ev.status IN ('deal_confirmed', 'booked', 'cancelled') THEN
    RAISE EXCEPTION 'This event already has a confirmed deal or is cancelled.';
  END IF;
  UPDATE quotations SET status = 'accepted', accepted_at = now(), sent_at = coalesce(sent_at, now()) WHERE id = p_quote;
  UPDATE events SET status = 'deal_confirmed', confirmed_at = now() WHERE id = ev.id;
  INSERT INTO bookings (event_id, quotation_line_id, option_id, hotel_name, room_type, rooms, quoted_net, check_in, check_out)
  SELECT ev.id, l.id, o.id, o.hotel_name, o.room_type || ', ' || o.board, l.rooms, l.net_rate, l.check_in, l.check_out
    FROM quotation_lines l JOIN hotel_options o ON o.id = l.option_id
   WHERE l.quotation_id = p_quote;
  SELECT sum(l.client_rate * l.rooms * (l.check_out - l.check_in)), min(l.check_in) INTO total, first_in
    FROM quotation_lines l WHERE l.quotation_id = p_quote;
  SELECT payment_days_before_arrival INTO pay_days FROM clients WHERE id = ev.client_id;
  due := greatest(current_date, coalesce(first_in, ev.check_in) - pay_days);
  INSERT INTO invoices (event_id, quotation_id, amount, due_date) VALUES (ev.id, p_quote, total, due)
  ON CONFLICT (event_id) DO UPDATE SET quotation_id = EXCLUDED.quotation_id, amount = EXCLUDED.amount,
                                       due_date = EXCLUDED.due_date;
  PERFORM log_activity('deal_confirmed', ev.id,
                       format('Deal confirmed for %s, sent to Manager and Operations', ev.name), true);
END $$;

-- Sales replaces a hotel that Operations could not book in GTBeds.
CREATE FUNCTION replace_failed_booking(p_booking int, p_option int, p_markup numeric) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE b bookings%ROWTYPE; q int; l int; opt hotel_options%ROWTYPE;
BEGIN
  PERFORM require_team('sales', 'manager');
  SELECT * INTO b FROM bookings WHERE id = p_booking FOR UPDATE;
  IF b.id IS NULL OR b.status <> 'failed' THEN RAISE EXCEPTION 'Only a hotel marked "not available" can be replaced.'; END IF;
  SELECT * INTO opt FROM hotel_options WHERE id = p_option AND event_id = b.event_id AND submitted;
  IF opt.id IS NULL THEN RAISE EXCEPTION 'Pick a submitted option of the same event.'; END IF;
  SELECT id INTO q FROM quotations WHERE event_id = b.event_id AND status = 'accepted';
  INSERT INTO quotation_lines (quotation_id, option_id, rooms, markup_pct, net_rate, client_rate, check_in, check_out)
  VALUES (q, opt.id, b.rooms, p_markup, opt.net_rate, round(opt.net_rate * (1 + p_markup / 100), 2), b.check_in, b.check_out)
  RETURNING id INTO l;
  UPDATE bookings SET status = 'cancelled', quotation_line_id = NULL, note = note || ' Replaced by ' || opt.hotel_name
   WHERE id = b.id;
  DELETE FROM quotation_lines WHERE id = b.quotation_line_id;
  INSERT INTO bookings (event_id, quotation_line_id, option_id, hotel_name, room_type, rooms, quoted_net, check_in, check_out)
  VALUES (b.event_id, l, opt.id, opt.hotel_name, opt.room_type || ', ' || opt.board, b.rooms, opt.net_rate, b.check_in, b.check_out);
  UPDATE invoices SET amount = (SELECT sum(client_rate * rooms * (check_out - check_in)) FROM quotation_lines WHERE quotation_id = q)
   WHERE event_id = b.event_id;
  UPDATE events SET status = 'deal_confirmed' WHERE id = b.event_id AND status = 'booked';
  PERFORM log_activity('alternative_offered', b.event_id,
                       format('Replaced %s with %s', b.hotel_name, opt.hotel_name), true);
END $$;

-- ------------------------------------------------------------------ Operations: GTBeds bookings
CREATE FUNCTION record_booking(
  p_booking int, p_ref text, p_hotel_conf text, p_net numeric, p_rooms int,
  p_free_cancel date, p_pay_by date, p_guests text) RETURNS boolean
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE s int := require_team('operations', 'manager'); b bookings%ROWTYPE; open_count int;
BEGIN
  SELECT * INTO b FROM bookings WHERE id = p_booking FOR UPDATE;
  IF b.id IS NULL OR b.status NOT IN ('to_book', 'confirmed') THEN
    RAISE EXCEPTION 'This hotel is not waiting to be booked.';
  END IF;
  IF coalesce(trim(p_ref), '') = '' THEN RAISE EXCEPTION 'Type the GTBeds booking reference.'; END IF;
  IF p_net IS NULL OR p_net < 0 THEN RAISE EXCEPTION 'Type the net rate you booked.'; END IF;
  UPDATE bookings SET status = 'confirmed', gtbeds_booking_ref = trim(p_ref), hotel_confirmation = coalesce(p_hotel_conf, ''),
         booked_net = p_net, rooms = coalesce(p_rooms, rooms), free_cancel_until = p_free_cancel,
         gtbeds_pay_by = p_pay_by, guest_names = coalesce(p_guests, ''), recorded_by = s, recorded_at = now()
   WHERE id = p_booking;
  SELECT count(*) INTO open_count FROM bookings WHERE event_id = b.event_id AND status IN ('to_book', 'failed');
  IF open_count = 0 THEN UPDATE events SET status = 'booked' WHERE id = b.event_id AND status = 'deal_confirmed'; END IF;
  PERFORM log_activity('booking_recorded', b.event_id, format('Booked %s in GTBeds (%s)', b.hotel_name, trim(p_ref)), true);
  RETURN p_net > b.quoted_net;
END $$;

CREATE FUNCTION mark_unavailable(p_booking int, p_note text) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE b bookings%ROWTYPE;
BEGIN
  PERFORM require_team('operations', 'manager');
  UPDATE bookings SET status = 'failed', note = coalesce(p_note, '') WHERE id = p_booking AND status = 'to_book'
  RETURNING * INTO b;
  IF b.id IS NULL THEN RAISE EXCEPTION 'This hotel is not waiting to be booked.'; END IF;
  PERFORM log_activity('booking_failed', b.event_id,
                       format('%s not available in GTBeds, Sales to offer an alternative', b.hotel_name), true);
END $$;

-- ------------------------------------------------------------------ Manager: payments
CREATE FUNCTION record_payment(p_direction text, p_event int, p_booking int, p_amount numeric,
                               p_paid_on date, p_method text, p_ref text) RETURNS int
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE s int := require_team('manager'); p int; n text;
BEGIN
  IF p_direction NOT IN ('from_client', 'to_gtbeds') THEN RAISE EXCEPTION 'Unknown payment direction.'; END IF;
  IF p_amount IS NULL OR p_amount <= 0 THEN RAISE EXCEPTION 'Amount must be more than zero.'; END IF;
  SELECT name INTO n FROM events WHERE id = p_event;
  IF n IS NULL THEN RAISE EXCEPTION 'Event not found.'; END IF;
  INSERT INTO payments (direction, event_id, booking_id, amount, paid_on, method, reference, recorded_by)
  VALUES (p_direction, p_event, p_booking, p_amount, coalesce(p_paid_on, current_date),
          coalesce(p_method, ''), coalesce(p_ref, ''), s)
  RETURNING id INTO p;
  PERFORM log_activity('payment_recorded', p_event,
                       CASE WHEN p_direction = 'from_client' THEN format('Recorded client payment for %s', n)
                            ELSE format('Recorded GTBeds payment for %s', n) END, false);
  RETURN p;
END $$;

-- ------------------------------------------------------------------ Manager: staff and roles
CREATE FUNCTION team_group(p_team text) RETURNS text
LANGUAGE sql IMMUTABLE AS $$
  SELECT CASE p_team WHEN 'operations' THEN 'ops_team' WHEN 'sales' THEN 'sales_team' WHEN 'manager' THEN 'manager_team' END
$$;

CREATE FUNCTION create_staff(p_login text, p_full_name text, p_email text, p_team text, p_password text) RETURNS int
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE id_ int;
BEGIN
  PERFORM require_team('manager');
  IF p_login !~ '^[a-z][a-z0-9_]{2,30}$' THEN
    RAISE EXCEPTION 'Sign-in name: 3 to 31 lowercase letters, digits or _ , starting with a letter.';
  END IF;
  IF team_group(p_team) IS NULL THEN RAISE EXCEPTION 'Unknown team.'; END IF;
  IF length(coalesce(p_password, '')) < 8 THEN RAISE EXCEPTION 'Password must be at least 8 characters.'; END IF;
  IF EXISTS (SELECT 1 FROM pg_roles WHERE rolname = p_login) THEN RAISE EXCEPTION 'That sign-in name is taken.'; END IF;
  EXECUTE format('CREATE ROLE %I LOGIN PASSWORD %L IN ROLE %I', p_login, p_password, team_group(p_team));
  INSERT INTO staff (login_name, full_name, email, team) VALUES (p_login, trim(p_full_name), coalesce(p_email, ''), p_team)
  RETURNING id INTO id_;
  PERFORM log_activity('staff_created', NULL, format('Added %s to %s', trim(p_full_name), p_team), false);
  RETURN id_;
END $$;

CREATE FUNCTION change_team(p_staff int, p_team text) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE st staff%ROWTYPE;
BEGIN
  PERFORM require_team('manager');
  SELECT * INTO st FROM staff WHERE id = p_staff;
  IF st.id IS NULL THEN RAISE EXCEPTION 'Staff member not found.'; END IF;
  IF st.login_name = session_user THEN RAISE EXCEPTION 'You cannot change your own role.'; END IF;
  IF team_group(p_team) IS NULL THEN RAISE EXCEPTION 'Unknown team.'; END IF;
  EXECUTE format('REVOKE ops_team, sales_team, manager_team FROM %I', st.login_name);
  EXECUTE format('GRANT %I TO %I', team_group(p_team), st.login_name);
  UPDATE staff SET team = p_team WHERE id = p_staff;
  PERFORM log_activity('role_changed', NULL, format('Moved %s to %s', st.full_name, p_team), false);
END $$;

CREATE FUNCTION set_staff_active(p_staff int, p_active boolean) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE st staff%ROWTYPE;
BEGIN
  PERFORM require_team('manager');
  SELECT * INTO st FROM staff WHERE id = p_staff;
  IF st.id IS NULL THEN RAISE EXCEPTION 'Staff member not found.'; END IF;
  IF st.login_name = session_user THEN RAISE EXCEPTION 'You cannot switch off your own access.'; END IF;
  EXECUTE format('ALTER ROLE %I %s', st.login_name, CASE WHEN p_active THEN 'LOGIN' ELSE 'NOLOGIN' END);
  UPDATE staff SET active = p_active WHERE id = p_staff;
  PERFORM log_activity('access_changed', NULL,
                       format('%s access for %s', CASE WHEN p_active THEN 'Restored' ELSE 'Removed' END, st.full_name), false);
END $$;

CREATE FUNCTION reset_password(p_staff int, p_password text) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE st staff%ROWTYPE;
BEGIN
  PERFORM require_team('manager');
  SELECT * INTO st FROM staff WHERE id = p_staff;
  IF st.id IS NULL THEN RAISE EXCEPTION 'Staff member not found.'; END IF;
  IF length(coalesce(p_password, '')) < 8 THEN RAISE EXCEPTION 'Password must be at least 8 characters.'; END IF;
  EXECUTE format('ALTER ROLE %I PASSWORD %L', st.login_name, p_password);
  PERFORM log_activity('password_reset', NULL, format('Reset password for %s', st.full_name), false);
END $$;

-- Deletes a staff member: their login is removed for good and they leave the staff lists, but their
-- name stays on the events, options, quotes, bookings and activity they worked on. The sign-in name
-- becomes free to use again.
CREATE FUNCTION delete_staff(p_staff int) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
DECLARE st staff%ROWTYPE;
BEGIN
  PERFORM require_team('manager');
  SELECT * INTO st FROM staff WHERE id = p_staff AND NOT deleted;
  IF st.id IS NULL THEN RAISE EXCEPTION 'Staff member not found.'; END IF;
  IF st.login_name = session_user THEN RAISE EXCEPTION 'You cannot delete your own account.'; END IF;
  IF st.team = 'manager' AND (SELECT count(*) FROM staff WHERE team = 'manager' AND active AND NOT deleted AND id <> st.id) = 0 THEN
    RAISE EXCEPTION 'You cannot delete the last Manager.';
  END IF;
  EXECUTE format('DROP ROLE IF EXISTS %I', st.login_name);
  UPDATE staff SET deleted = true, active = false, login_name = st.login_name || '~deleted~' || st.id WHERE id = st.id;
  PERFORM log_activity('staff_deleted', NULL, format('Deleted the account of %s (%s)', st.full_name, st.login_name), false);
END $$;

-- Any staff member changes their OWN password (the app checks the current password first).
CREATE FUNCTION change_my_password(p_password text) RETURNS void
LANGUAGE plpgsql SECURITY DEFINER SET search_path = app, pg_temp AS $$
BEGIN
  IF me() IS NULL THEN RAISE EXCEPTION 'Your account is not an active staff member.' USING ERRCODE = '42501'; END IF;
  IF length(coalesce(p_password, '')) < 8 THEN RAISE EXCEPTION 'Password must be at least 8 characters.'; END IF;
  EXECUTE format('ALTER ROLE %I PASSWORD %L', session_user, p_password);
  PERFORM log_activity('password_changed', NULL, 'Changed their own password', false);
END $$;

-- ------------------------------------------------------------------ function permissions
REVOKE EXECUTE ON ALL FUNCTIONS IN SCHEMA app FROM PUBLIC;
GRANT EXECUTE ON FUNCTION my_team(), me(), change_my_password(text) TO ops_team, sales_team, manager_team;
GRANT EXECUTE ON FUNCTION send_event(text,text,text,text,date,date,int,text,int,numeric,numeric,date,text,int,int),
                          cancel_event(int,text), record_payment(text,int,int,numeric,date,text,text),
                          create_staff(text,text,text,text,text), change_team(int,text),
                          set_staff_active(int,boolean), reset_password(int,text), delete_staff(int)
      TO manager_team;
GRANT EXECUTE ON FUNCTION add_option(int,text,int,numeric,text,text,numeric,int,date,text,text),
                          update_option(int,text,int,numeric,text,text,numeric,int,date,text,text),
                          delete_option(int), attach_file(int,text,bytea), submit_options(int),
                          record_booking(int,text,text,numeric,int,date,date,text), mark_unavailable(int,text)
      TO ops_team, manager_team;
GRANT EXECUTE ON FUNCTION save_quotation(int,int[],int[],numeric[],text,date[],date[]), mark_quote_sent(int),
                          confirm_deal(int), replace_failed_booking(int,int,numeric)
      TO sales_team, manager_team;
