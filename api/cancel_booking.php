<?php
/**
 * FILE: api/cancel_booking.php
 * Chức năng: Cho phép người gửi (hoặc Quản trị viên) hủy đơn đặt tủ đang ACTIVE trước khi bỏ/lấy hàng,
 * mở lại ngăn tủ về trạng thái AVAILABLE và ghi Audit Log.
 */
declare(strict_types=1);

require_once __DIR__ . '/bootstrap.php';
requireMethod('POST');

$user = requireAuthUser(false);
if (empty($user['has_locker_access'])) {
    jsonError('Tài khoản của bạn chưa có quyền sử dụng hệ thống tủ.', 403);
}

$body = getRequestJson();
$bookingId = (int) ($body['booking_id'] ?? 0);
if ($bookingId <= 0) {
    jsonError('Thiếu mã đơn hàng (booking_id).', 422);
}

$bRes = supabaseRequest('GET', '/rest/v1/bookings?id=eq.' . $bookingId . '&select=*&limit=1');
if (!$bRes['ok'] || empty($bRes['data'])) {
    jsonError('Không tìm thấy đơn hàng #' . $bookingId . '.', 404);
}
$booking = $bRes['data'][0];

$isOwner = ($booking['sender_id'] ?? '') === $user['id']
    || strcasecmp((string) ($booking['sender_email'] ?? ''), $user['email']) === 0;
if (!$isOwner && empty($user['is_company'])) {
    jsonError('Bạn không có quyền hủy đơn hàng này.', 403);
}

if (strtoupper((string) ($booking['status'] ?? '')) !== 'ACTIVE') {
    jsonError('Chỉ hủy được đơn hàng đang chờ xử lý (ACTIVE).', 409);
}

$lockerId = (int) ($booking['locker_id'] ?? 0);
$lockerRes = supabaseRequest('GET', '/rest/v1/lockers?id=eq.' . $lockerId . '&select=*&limit=1');
$locker = ($lockerRes['ok'] && !empty($lockerRes['data'])) ? $lockerRes['data'][0] : null;

if ($locker && !empty($locker['has_item']) && empty($user['is_company'])) {
    jsonError('Hàng đã được bỏ vào tủ, vui lòng dùng OTP nhận hàng để lấy hoặc liên hệ Quản trị viên.', 409);
}

$cancelRes = supabaseRequest('PATCH', '/rest/v1/bookings?id=eq.' . $bookingId . '&status=eq.ACTIVE', [
    'status' => 'CANCELLED',
], ['Prefer: return=representation']);

if (!$cancelRes['ok'] || empty($cancelRes['data'])) {
    jsonError('Không hủy được đơn hàng này.', 409);
}

$updatedLocker = null;
if ($lockerId > 0) {
    $lPatch = supabaseRequest('PATCH', '/rest/v1/lockers?id=eq.' . $lockerId, [
        'status' => 'AVAILABLE',
        'target_temp' => 25.0,
        'pwm_power' => 0,
        'door_locked' => true,
        'has_item' => false,
        'active_category' => null,
        'active_shipper_otp' => null,
        'active_receiver_otp' => null,
        'wrong_attempts' => 0,
        'lockout_until' => null,
        'pending_cmd' => 'REMOTE_LOCK',
        'updated_at' => gmdate('c'),
    ], ['Prefer: return=representation']);
    $updatedLocker = ($lPatch['ok'] && !empty($lPatch['data'])) ? $lPatch['data'][0] : null;
}

$slot = (int) ($booking['slot'] ?? $lockerId);
logAuditEvent($user['email'], $user['is_company'] ? 'COMPANY_ADMIN' : $user['role'], 'CANCEL_BOOKING', $lockerId, [
    'booking_id' => $bookingId,
    'sender_email' => $booking['sender_email'] ?? '',
    'recipient_email' => $booking['recipient_email'] ?? '',
]);

jsonResponse([
    'ok' => true,
    'message' => 'Đã hủy đơn #SL' . sprintf('%05d', $bookingId) . ' và trả lại Tủ ' . sprintf('%02d', $slot) . '.',
    'booking_id' => $bookingId,
    'locker_id' => $lockerId,
    'locker' => $updatedLocker,
]);
