import crypto from 'crypto';
import { NextRequest, NextResponse } from 'next/server';
import { z } from 'zod';

import { createAdminClient } from '@/lib/supabase/server';

export const dynamic = 'force-dynamic';

const telemetrySchema = z.object({
  unique_code: z.string().length(8),
  type: z.enum(['sensor', 'motor']),
  moisture: z.number().min(0).max(100).optional(),
  battery: z.number().min(0).max(100).optional(),
  packet_number: z.number().optional(),
  timestamp: z.number().optional(),
});

export async function POST(request: NextRequest) {
  try {
    const deviceKey = request.headers.get('X-Device-Key');
    if (!deviceKey) {
      return NextResponse.json(
        { error: 'Missing X-Device-Key header' },
        { status: 401 }
      );
    }

    const keyHash = crypto
      .createHash('sha256')
      .update(deviceKey)
      .digest('hex');

    const supabase = createAdminClient() as any;

    const { data: device, error: deviceError } = await supabase
      .from('devices')
      .select('id, user_id, device_type, unique_code, is_active')
      .eq('api_key_hash', keyHash)
      .eq('is_active', true)
      .single();

    if (deviceError || !device) {
      return NextResponse.json(
        { error: 'Invalid device key' },
        { status: 401 }
      );
    }

    const body = await request.json();
    const validated = telemetrySchema.parse(body);

    if (validated.type !== device.device_type) {
      return NextResponse.json(
        { error: 'Device type mismatch' },
        { status: 400 }
      );
    }

    if (validated.unique_code !== device.unique_code) {
      return NextResponse.json(
        { error: 'Unique code mismatch' },
        { status: 400 }
      );
    }

    await supabase
      .from('devices')
      .update({ last_seen: new Date().toISOString() })
      .eq('id', device.id);

    if (validated.type === 'sensor') {
      const { data: sensor } = await supabase
        .from('sensors')
        .select('id, moisture_threshold')
        .eq('unique_code', validated.unique_code)
        .eq('device_id', device.id)
        .single();

      if (sensor) {
        await supabase.from('telemetry').insert({
          sensor_id: sensor.id,
          moisture: validated.moisture ?? 0,
          battery: validated.battery ?? null,
          packet_number: validated.packet_number ?? null,
        });

        await supabase
          .from('sensors')
          .update({
            last_moisture: validated.moisture,
            last_battery: validated.battery,
          })
          .eq('id', sensor.id);

        if (
          validated.moisture !== undefined &&
          validated.moisture < sensor.moisture_threshold
        ) {
          await supabase.from('events').insert({
            user_id: device.user_id,
            sensor_id: sensor.id,
            event_type: 'low_moisture',
            message: `Low moisture: ${validated.moisture}%`,
            metadata: { moisture: validated.moisture },
          });
        }
      }
    }

    return NextResponse.json({
      status: 'ok',
      ack: true,
      config: {
        next_poll_minutes: 240,
      },
    });
  } catch (error) {
    console.error('Telemetry error:', error);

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
