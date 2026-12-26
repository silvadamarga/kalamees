-- Supabase project "kalamees": which IP address each player's saves and records come from (Silver, Dec 23), to tell bots
-- from players. Private: RLS on with no policies and no grants, so the game's key can't read it, only the dashboard can.
-- An address is deleted 30 days after that player last used it (a pg_cron job, every night).
-- player is the id in winters, bear_runs, were_runs, week_fish, respect, fish_records and save_backups. The page needs no change: triggers on those
-- tables write it. Safe to run again.
begin;

create table if not exists public.player_ips (
  player uuid not null,
  ip inet not null,
  src text not null,          -- cf: Cloudflare's own header; xff: x-forwarded-for, which a client can fake
  first_at timestamptz not null default now(),
  last_at timestamptz not null default now(),
  primary key (player, ip)
);
create index if not exists player_ips_ip on public.player_ips (ip);
create index if not exists player_ips_last_at on public.player_ips (last_at);
alter table public.player_ips enable row level security;
revoke all on public.player_ips from public, anon, authenticated;

create or replace function public.log_player_ip()
returns trigger language plpgsql security definer set search_path to 'public'
as $function$
declare h json; cf text; a text;
begin
  h := nullif(current_setting('request.headers', true), '')::json;     -- none when run from the dashboard
  cf := nullif(trim(h ->> 'cf-connecting-ip'), '');
  a := coalesce(cf, nullif(trim(split_part(h ->> 'x-forwarded-for', ',', 1)), ''));
  if a is not null then
    insert into player_ips as p (player, ip, src) values (new.player, a::inet, case when cf is null then 'xff' else 'cf' end)
      on conflict (player, ip) do update set last_at = now(), src = excluded.src
      where p.last_at < now() - interval '10 minutes';                  -- saves come every minute
  end if;
  return null;
exception when others then
  return null;                                                         -- a save or record must never fail because of this
end $function$;
revoke all on function public.log_player_ip() from public, anon, authenticated;

create or replace trigger log_player_ip after insert or update on public.winters for each row execute function public.log_player_ip();
create or replace trigger log_player_ip after insert or update on public.bear_runs for each row execute function public.log_player_ip();
create or replace trigger log_player_ip after insert or update on public.were_runs for each row execute function public.log_player_ip();   -- the table is made in hiscores.sql
create or replace trigger log_player_ip after insert or update on public.week_fish for each row execute function public.log_player_ip();   -- this one too
create or replace trigger log_player_ip after insert or update on public.respect for each row execute function public.log_player_ip();   -- and this one
create or replace trigger log_player_ip after insert or update on public.fish_records for each row execute function public.log_player_ip();
create or replace trigger log_player_ip after insert or update on public.save_backups for each row execute function public.log_player_ip();

create extension if not exists pg_cron;
select cron.schedule('player_ips_30_days', '17 3 * * *', $$delete from public.player_ips where last_at < now() - interval '30 days'$$);

commit;

-- To look: addresses with several players (a family, a school or a phone network can share one, so look before deleting)
-- select ip, count(*) as players, min(first_at) as first, max(last_at) as last,
--   array_agg(distinct (select w.name from winters w where w.player = p.player order by w.at desc limit 1)) as names
--   from player_ips p group by ip having count(*) > 1 order by players desc;
