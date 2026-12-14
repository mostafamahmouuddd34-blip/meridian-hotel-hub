-- Sample data for development. Companies, hotels and GTBeds references are fictional.
-- Run as the superuser after schema.sql, with psql variables pw_ahmed, pw_nour, pw_karim,
-- pw_salma, pw_youssef, pw_mariam, pw_mustafa (setup-db.ps1 reads them from the credentials file).
\set ON_ERROR_STOP on
SET search_path = app, pg_temp;

-- Logins are cluster-wide, so they are created once and shared by meridian and meridian_test.
SELECT format('CREATE ROLE %I LOGIN PASSWORD %L IN ROLE %I', r.login, r.pw, r.grp)
FROM (VALUES ('ahmed', :'pw_ahmed', 'manager_team'), ('nour', :'pw_nour', 'ops_team'),
             ('karim', :'pw_karim', 'ops_team'), ('salma', :'pw_salma', 'sales_team'),
             ('youssef', :'pw_youssef', 'sales_team'), ('mariam', :'pw_mariam', 'sales_team'),
             ('mustafa', :'pw_mustafa', 'manager_team')) AS r(login, pw, grp)
WHERE NOT EXISTS (SELECT 1 FROM pg_roles WHERE rolname = r.login) \gexec

INSERT INTO staff (id, login_name, full_name, email, team) VALUES
 (1, 'ahmed',   'Ahmed Mostafa', 'ahmed@meridian.example',   'manager'),
 (2, 'nour',    'Nour Adel',     'nour@meridian.example',    'operations'),
 (3, 'karim',   'Karim Fathy',   'karim@meridian.example',   'operations'),
 (4, 'salma',   'Salma Hassan',  'salma@meridian.example',   'sales'),
 (5, 'youssef', 'Youssef Samir', 'youssef@meridian.example', 'sales'),
 (6, 'mariam',  'Mariam Ali',    'mariam@meridian.example',  'sales'),
 (7, 'mustafa', 'Mustafa',       'mustafa@meridian.example', 'manager');
SELECT setval('staff_id_seq', 7);

INSERT INTO clients (id, name, contact_name, contact_email, country, payment_days_before_arrival) VALUES
 (1, 'Nordlicht Expo GmbH',      'Lena Vogt',     'lena@nordlicht.example',  'Germany',   30),
 (2, 'Pacific Summit Partners',  'Daniel Tan',    'daniel@pacific.example',  'Singapore', 21),
 (3, 'Iberia Congress Group',    'Marta Ruiz',    'marta@iberia.example',    'Spain',     30),
 (4, 'Gulf Events FZ',           'Omar Haddad',   'omar@gulfevents.example', 'UAE',       14),
 (5, 'Baltic Forum AB',          'Erik Lund',     'erik@baltic.example',     'Sweden',    14),
 (6, 'Nile Exhibitions',         'Hana Farouk',   'hana@nile.example',       'Egypt',     21);
SELECT setval('clients_id_seq', 6);

-- d = today, so the dashboards always look current
INSERT INTO events (id, client_id, name, city, venue, check_in, check_out, rooms_needed, room_type, star_rating,
                    budget_per_night, max_distance_km, options_due, notes, status, ops_assignee, sales_assignee,
                    created_by, created_at, submitted_at, submitted_by, confirmed_at) VALUES
 (1, 1, 'Digital Health Berlin', 'Berlin', 'CityCube Berlin', current_date + 175, current_date + 178, 25, 'Single', 4,
  150, 3, current_date + 4, 'Speakers need quiet rooms.', 'sent', 2, 4, 1, now() - interval '3 days', NULL, NULL, NULL),
 (2, 2, 'Asia Health Leaders Forum', 'Singapore', 'Marina Bay Expo', current_date + 60, current_date + 63, 30, 'Double', 5,
  320, 2, current_date - 12, '', 'options_submitted', 3, 5, 1, now() - interval '16 days', now() - interval '11 days', 3, NULL),
 (3, 3, 'World Dental Congress', 'Barcelona', 'Fira Gran Via', current_date + 120, current_date + 124, 50, 'Double', 4,
  180, 3, current_date - 18, 'Group check-in desk requested.', 'deal_confirmed', 2, 4, 1, now() - interval '25 days',
  now() - interval '20 days', 2, now() - interval '2 hours'),
 (4, 4, 'Future Energy Summit', 'Dubai', 'World Trade Centre', current_date + 30, current_date + 33, 40, 'Single', 4,
  240, 2, current_date - 30, '', 'deal_confirmed', 3, 6, 1, now() - interval '40 days', now() - interval '36 days', 3,
  now() - interval '5 days'),
 (5, 5, 'Nordic Fintech Week', 'Stockholm', 'Stockholmsmassan', current_date + 14, current_date + 17, 20, 'Single', 4,
  190, 4, current_date - 45, '', 'booked', 2, 5, 1, now() - interval '60 days', now() - interval '55 days', 2,
  now() - interval '30 days'),
 (6, 6, 'Cairo Medical Expo', 'Cairo', 'Egypt International Exhibition Center', current_date + 90, current_date + 93, 35,
  'Double', 5, 160, 5, current_date - 6, '', 'quoted', 3, 6, 1, now() - interval '10 days', now() - interval '6 days', 3, NULL);
SELECT setval('events_id_seq', 6);

INSERT INTO hotel_options (id, event_id, hotel_name, stars, distance_km, room_type, board, net_rate, rooms_available,
                           rate_valid_until, gtbeds_ref, cancellation_policy, submitted, created_by) VALUES
 (1, 1, 'Westend Messe Inn',        4, 2.4, 'Standard Single', 'BB', 138, 25, current_date + 10, 'GTB-Q-951230', 'Free until 30 days before arrival', false, 2),
 (2, 1, 'Charlotten Suites',        4, 1.1, 'Single Studio',   'RO', 146, 18, current_date + 10, 'GTB-Q-951244', 'Non-refundable after confirmation', false, 2),
 (3, 2, 'Bayfront Pavilion',        5, 0.6, 'Deluxe King',     'BB', 305, 20, current_date + 1,  'GTB-Q-948810', 'Free until 21 days before arrival', true, 3),
 (4, 2, 'Marina Gate Hotel',        4, 1.8, 'Superior Double', 'RO', 192, 30, current_date + 2,  'GTB-Q-948822', 'Free until 14 days before arrival', true, 3),
 (5, 3, 'Hotel Montjuic Plaza',     4, 1.2, 'Standard Double', 'BB', 152, 30, current_date + 5,  'GTB-Q-940101', 'Free until 30 days before arrival', true, 2),
 (6, 3, 'Gran Via Business Hotel',  4, 0.8, 'Executive Single','BB', 138, 20, current_date + 5,  'GTB-Q-940115', 'Free until 30 days before arrival', true, 2),
 (7, 3, 'Plaza Europa Rooms',       3, 2.5, 'Twin',            'RO',  99, 40, current_date + 5,  'GTB-Q-940120', 'Non-refundable', true, 2),
 (8, 4, 'Trade Centre Residence',   4, 0.4, 'Studio Single',   'BB', 198, 18, current_date + 3,  'GTB-Q-936600', 'Free until 7 days before arrival', true, 3),
 (9, 4, 'Emirates Gate Hotel',      4, 1.5, 'Superior Single', 'BB', 205, 22, current_date + 3,  'GTB-Q-936615', 'Free until 7 days before arrival', true, 3),
 (10, 5, 'Harbour Lights Hotel',    4, 1.0, 'Standard Single', 'BB', 172, 20, current_date - 20, 'GTB-Q-930001', 'Non-refundable', true, 2),
 (11, 6, 'Nile Corniche Grand',     5, 4.2, 'Deluxe Double',   'BB', 141, 35, current_date + 8,  'GTB-Q-944400', 'Free until 14 days before arrival', true, 3),
 (12, 6, 'Heliopolis Tower Hotel',  4, 2.1, 'Superior Double', 'HB', 118, 30, current_date + 8,  'GTB-Q-944412', 'Free until 14 days before arrival', true, 3);
SELECT setval('hotel_options_id_seq', 12);

INSERT INTO quotations (id, event_id, status, created_by, created_at, sent_at, accepted_at) VALUES
 (1, 3, 'accepted', 4, now() - interval '10 days', now() - interval '9 days', now() - interval '2 hours'),
 (2, 4, 'accepted', 6, now() - interval '20 days', now() - interval '19 days', now() - interval '5 days'),
 (3, 5, 'accepted', 5, now() - interval '50 days', now() - interval '49 days', now() - interval '30 days'),
 (4, 6, 'sent',     6, now() - interval '4 days',  now() - interval '3 days',  NULL);
SELECT setval('quotations_id_seq', 4);

INSERT INTO quotation_lines (id, quotation_id, option_id, rooms, markup_pct, net_rate, client_rate) VALUES
 (1, 1, 5, 30, 18, 152, 179.36),
 (2, 1, 6, 20, 18, 138, 162.84),
 (3, 2, 8, 18, 15, 198, 227.70),
 (4, 2, 9, 22, 15, 205, 235.75),
 (5, 3, 10, 20, 20, 172, 206.40),
 (6, 4, 11, 20, 22, 141, 172.02),
 (7, 4, 12, 15, 22, 118, 143.96);
SELECT setval('quotation_lines_id_seq', 7);

INSERT INTO bookings (id, event_id, quotation_line_id, option_id, hotel_name, room_type, rooms, quoted_net, status,
                      gtbeds_booking_ref, hotel_confirmation, booked_net, free_cancel_until, gtbeds_pay_by,
                      guest_names, recorded_by, recorded_at) VALUES
 (1, 3, 1, 5,  'Hotel Montjuic Plaza',    'Standard Double, BB', 30, 152, 'to_book', '', '', NULL, NULL, NULL, '', NULL, NULL),
 (2, 3, 2, 6,  'Gran Via Business Hotel', 'Executive Single, BB', 20, 138, 'to_book', '', '', NULL, NULL, NULL, '', NULL, NULL),
 (3, 4, 3, 8,  'Trade Centre Residence',  'Studio Single, BB', 18, 198, 'to_book', '', '', NULL, NULL, NULL, '', NULL, NULL),
 (4, 4, 4, 9,  'Emirates Gate Hotel',     'Superior Single, BB', 22, 205, 'confirmed', 'GTB-B-77120', 'EGH-55102', 210,
  current_date + 23, current_date + 9, 'Rooming list to follow', 3, now() - interval '4 days'),
 (5, 5, 5, 10, 'Harbour Lights Hotel',    'Standard Single, BB', 20, 172, 'confirmed', 'GTB-B-70988', 'HLH-2231', 172,
  NULL, current_date - 10, 'See rooming list', 2, now() - interval '28 days');
SELECT setval('bookings_id_seq', 5);

INSERT INTO invoices (event_id, quotation_id, amount, due_date, issued_at) VALUES
 (3, 1, (30 * 179.36 + 20 * 162.84) * 4, current_date + 90, now() - interval '2 hours'),
 (4, 2, (18 * 227.70 + 22 * 235.75) * 3, current_date + 16, now() - interval '5 days'),
 (5, 3, (20 * 206.40) * 3,               current_date,      now() - interval '30 days');

INSERT INTO payments (direction, event_id, booking_id, amount, paid_on, method, reference, recorded_by) VALUES
 ('from_client', 5, NULL, 12384.00, current_date - 12, 'Bank transfer', 'BAL-4471', 1),
 ('to_gtbeds',   5, 5,    10320.00, current_date - 11, 'Bank transfer', 'GTB-PAY-0931', 1),
 ('from_client', 4, NULL, 10000.00, current_date - 3,  'Bank transfer', 'GULF-882', 1);

-- Activity over the last week (team performance reads this)
INSERT INTO activity_log (staff_id, team, kind, event_id, summary, is_task, at) VALUES
 (1, 'manager',    'event_sent',        1, 'Sent Digital Health Berlin to Operations, 25 rooms', true,  now() - interval '3 days'),
 (2, 'operations', 'option_added',      1, 'Added hotel option Westend Messe Inn', false, now() - interval '1 day 3 hours'),
 (2, 'operations', 'option_added',      1, 'Added hotel option Charlotten Suites', false, now() - interval '1 day 2 hours'),
 (3, 'operations', 'options_submitted', 6, 'Submitted 2 hotel options for Cairo Medical Expo to Sales', true, now() - interval '6 days'),
 (3, 'operations', 'booking_recorded',  4, 'Booked Emirates Gate Hotel in GTBeds (GTB-B-77120)', true, now() - interval '4 days'),
 (6, 'sales',      'quote_sent',        6, 'Sent quotation to the client for Cairo Medical Expo', true, now() - interval '3 days'),
 (6, 'sales',      'deal_confirmed',    4, 'Deal confirmed for Future Energy Summit, sent to Manager and Operations', true, now() - interval '5 days'),
 (4, 'sales',      'quote_sent',        3, 'Sent quotation to the client for World Dental Congress', true, now() - interval '9 days'),
 (4, 'sales',      'deal_confirmed',    3, 'Deal confirmed for World Dental Congress, sent to Manager and Operations', true, now() - interval '2 hours'),
 (1, 'manager',    'payment_recorded',  4, 'Recorded client payment for Future Energy Summit', false, now() - interval '3 days'),
 (5, 'sales',      'quote_saved',       2, 'Saved quotation for Asia Health Leaders Forum', false, now() - interval '1 day'),
 (2, 'operations', 'options_submitted', 3, 'Submitted 3 hotel options for World Dental Congress to Sales', true, now() - interval '20 days'),
 (3, 'operations', 'options_submitted', 2, 'Submitted 2 hotel options for Asia Health Leaders Forum to Sales', true, now() - interval '11 days'),
 (3, 'operations', 'options_submitted', 4, 'Submitted 2 hotel options for Future Energy Summit to Sales', true, now() - interval '36 days'),
 (2, 'operations', 'options_submitted', 5, 'Submitted 1 hotel options for Nordic Fintech Week to Sales', true, now() - interval '55 days'),
 (2, 'operations', 'booking_recorded',  5, 'Booked Harbour Lights Hotel in GTBeds (GTB-B-70988)', true, now() - interval '28 days'),
 (5, 'sales',      'deal_confirmed',    5, 'Deal confirmed for Nordic Fintech Week, sent to Manager and Operations', true, now() - interval '30 days');
