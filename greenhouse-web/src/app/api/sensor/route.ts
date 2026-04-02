import crypto from 'crypto';
import { NextRequest, NextResponse } from 'next/server';
import { z } from 'zod';

import { createClient } from '@/lib/supabase/server';

export const dynamic = 'force-dynamic';

const sensorSchema = z.object({
  unique_code: z.string().length(8),
  sleep_time: z.number().min(60).max(1440).optional(),
  moisture_threshold: z.number().min(0).max(100).optional(),
  motor_id: z.string().uuid().optional(),
  bed_number: z.number().min(1).max(100).optional(),
});

export async function GET(_request: NextRequest) {
  try {
    const supabase = createClient() as any;
    const {
      data: { user },
    } = await supabase.auth.getUser();

    if (!user) {
      return NextResponse.json({ error: 'Unauthorized' }, { status: 401 });
    }

    const { data: sensors, error } = await supabase
      .from('sensors')
      .select(`
        *,
        devices!inner (
          last_seen,
          firmware_version,
          location,
          is_active
        ),
        motors (
          id,
          unique_code,
          bed_number
        )
      `)
      .eq('user_id', user.id)
      .eq('devices.is_active', true)
      .order('bed_number', { ascending: true });

    if (error) {
      throw error;
    }

    return NextResponse.json({ sensors });
  } catch (error) {
    console.error('Get sensors error:', error);
    return NextResponse.json(
      { error: 'Internal server error' },
      { status: 500 }
    );
  }
}

export async function POST(request: NextRequest) {
  try {
    const supabase = createClient() as any;
    const {
      data: { user },
    } = await supabase.auth.getUser();

    if (!user) {
      return NextResponse.json({ error: 'Unauthorized' }, { status: 401 });
    }

    const body = await request.json();
    const validated = sensorSchema.parse(body);

    const { data: subscription } = await supabase
      .from('subscriptions')
      .select('devices_limit')
      .eq('user_id', user.id)
      .single();

    const { count } = await supabase
      .from('devices')
      .select('*', { count: 'exact', head: true })
      .eq('user_id', user.id)
      .eq('is_active', true);

    const limit = subscription?.devices_limit ?? 3;
    if ((count ?? 0) >= limit) {
      return NextResponse.json(
        {
          error: 'Device limit reached',
          limit,
          upgrade_url: '/billing/upgrade',
        },
        { status: 403 }
      );
    }

    const apiKey = `sk_live_${crypto.randomBytes(24).toString('hex')}`;
    const apiKeyHash = crypto
      .createHash('sha256')
      .update(apiKey)
      .digest('hex');

    const { data: device, error: deviceError } = await supabase
      .from('devices')
      .insert({
        user_id: user.id,
        unique_code: validated.unique_code,
        device_type: 'sensor',
        api_key_hash: apiKeyHash,
        is_active: true,
      })
      .select()
      .single();

    if (deviceError) {
      throw deviceError;
    }

    const { data: sensor, error: sensorError } = await supabase
      .from('sensors')
      .insert({
        user_id: user.id,
        device_id: device.id,
        unique_code: validated.unique_code,
        poll_interval_minutes: validated.sleep_time ?? 240,
        moisture_threshold: validated.moisture_threshold ?? 30,
        motor_id: validated.motor_id,
        bed_number: validated.bed_number ?? 1,
      })
      .select()
      .single();

    if (sensorError) {
      throw sensorError;
    }

    return NextResponse.json({
      sensor,
      api_key: apiKey,
    });
  } catch (error) {
    console.error('Create sensor error:', error);

    if (error instanceof z.ZodError) {
      return NextResponse.json(
        { error: 'Invalid data', details: error.errors },
        { status: 400 }
      );
    }

    return NextResponse.json(
      { error: 'Internal server error' },
      { status: 500 }
    );
  }
}
