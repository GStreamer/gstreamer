/*
 * GStreamer
 * Copyright (C) 2023 Igalia, S.L.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "gstvkoperation.h"
#include "gstvkphysicaldevice-private.h"

/**
 * SECTION:vkoperation
 * @title: GstVulkanOperation
 * @short_description: Vulkan Operation
 * @see_also: #GstVulkanCommandPool, #GstVulkanCommandBuffer
 *
 * A #GstVulkanOperation abstract a queue operation for images adding
 * automatically semaphores and barriers. It uses Synchronization2 extension if
 * available. Also it enables a VkQueryPool if it's possible and it's requested.
 *
 * Since: 1.24
 */

typedef struct _GstVulkanDependencyFrame GstVulkanDependencyFrame;

struct _GstVulkanDependencyFrame
{
  GstVulkanImageMemory *mem[GST_VIDEO_MAX_PLANES];
  GstVulkanBarrierImageInfo old_info[GST_VIDEO_MAX_PLANES];
  GstVulkanBarrierImageInfo new_info[GST_VIDEO_MAX_PLANES];
  gboolean updated;
  gboolean semaphored;
};

struct _GstVulkanOperationPrivate
{
  GstVulkanCommandPool *cmd_pool;
  GstVulkanTrashList *trash_list;
  GstVulkanBarrierState *barriers;

  VkQueryPool query_pool;
  VkQueryType query_type;
#if defined(VK_KHR_video_maintenance1)
  VkVideoInlineQueryInfoKHR inline_query;
#endif
  guint n_queries;
  gsize query_data_size;
  gsize query_data_stride;
  gpointer query_data;
  gboolean op_submitted;

  GstVulkanFence *last_fence;

  gboolean has_sync2;
  gboolean has_video;
  gboolean has_timeline;
  gboolean has_video_maintenance1;
  gboolean use_inline_query;

  struct
  {
    GArray *wait_semaphores;
    GArray *signal_semaphores;
    GPtrArray *semaphores;

    /* Used by legacy vkQueueSubmit, with or without timeline semaphores. */
    GArray *wait_dst_stage_mask;
    /* Timeline values for legacy vkQueueSubmit. */
    GArray *wait_semaphore_values;
    GArray *signal_semaphore_values;
  } deps;

#if defined(VK_KHR_synchronization2)
  PFN_vkQueueSubmit2KHR QueueSubmit2;
#endif
};

enum
{
  PROP_COMMAND_POOL = 1,
  N_PROPERTIES,
};

static GParamSpec *g_properties[N_PROPERTIES];

GST_DEBUG_CATEGORY_STATIC (GST_CAT_VULKAN_OPERATION);
#define GST_CAT_DEFAULT GST_CAT_VULKAN_OPERATION

#define GET_PRIV(operation) ((GstVulkanOperationPrivate *)              \
  gst_vulkan_operation_get_instance_private (GST_VULKAN_OPERATION (operation)))

#define gst_vulkan_operation_parent_class parent_class
G_DEFINE_TYPE_WITH_CODE (GstVulkanOperation, gst_vulkan_operation,
    GST_TYPE_OBJECT, G_ADD_PRIVATE (GstVulkanOperation)
    GST_DEBUG_CATEGORY_INIT (GST_CAT_VULKAN_OPERATION,
        "vulkanoperation", 0, "Vulkan Operation"));

static void
gst_vulkan_operation_set_property (GObject * object, guint prop_id,
    const GValue * value, GParamSpec * pspec)
{
  GstVulkanOperationPrivate *priv = GET_PRIV (object);

  switch (prop_id) {
    case PROP_COMMAND_POOL:
      /* G_PARAM_CONSTRUCT_ONLY */
      g_assert (!priv->cmd_pool);
      priv->cmd_pool = g_value_dup_object (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}

static void
gst_vulkan_operation_get_property (GObject * object, guint prop_id,
    GValue * value, GParamSpec * pspec)
{
  GstVulkanOperationPrivate *priv = GET_PRIV (object);

  switch (prop_id) {
    case PROP_COMMAND_POOL:
      g_value_set_object (value, priv->cmd_pool);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}

static void
gst_vulkan_operation_constructed (GObject * object)
{
  GstVulkanOperation *self = GST_VULKAN_OPERATION (object);
  GstVulkanOperationPrivate *priv = GET_PRIV (self);
  GstVulkanDevice *device = priv->cmd_pool->queue->device;

  priv->has_sync2 =
      gst_vulkan_physical_device_has_feature_synchronization2
      (device->physical_device);

  priv->has_timeline =
      gst_vulkan_physical_device_has_feature_timeline_semaphore
      (device->physical_device);

  if (priv->has_sync2) {
    gboolean vulkan_1_3 =
        gst_vulkan_physical_device_check_api_version (device->physical_device,
        1, 3, 0);

    if (vulkan_1_3) {
      priv->QueueSubmit2 =
          gst_vulkan_device_get_proc_address (device, "vkQueueSubmit2");
    }

    if (!priv->QueueSubmit2) {
      priv->QueueSubmit2 =
          gst_vulkan_device_get_proc_address (device, "vkQueueSubmit2KHR");
    }

    priv->has_sync2 = priv->QueueSubmit2 != NULL;
  }
#if defined(VK_KHR_video_queue)
  priv->has_video = gst_vulkan_device_is_extension_enabled (device,
      VK_KHR_VIDEO_QUEUE_EXTENSION_NAME);
#endif
  priv->has_video_maintenance1 =
      gst_vulkan_physical_device_has_feature_video_maintenance1
      (device->physical_device);

  priv->barriers = gst_vulkan_barrier_state_new (device);

#if defined(VK_KHR_timeline_semaphore)
#if defined(VK_KHR_synchronization2)
  if (priv->has_sync2 && priv->has_timeline) {
    priv->deps.signal_semaphores =
        g_array_new (FALSE, FALSE, sizeof (VkSemaphoreSubmitInfoKHR));
    priv->deps.wait_semaphores =
        g_array_new (FALSE, FALSE, sizeof (VkSemaphoreSubmitInfoKHR));
  } else
#endif /* synchronization2 */
  if (priv->has_timeline) {
    priv->deps.signal_semaphores =
        g_array_new (FALSE, FALSE, sizeof (VkSemaphore));
    priv->deps.wait_semaphores =
        g_array_new (FALSE, FALSE, sizeof (VkSemaphore));
    priv->deps.wait_dst_stage_mask =
        g_array_new (FALSE, FALSE, sizeof (VkPipelineStageFlags));
    priv->deps.wait_semaphore_values =
        g_array_new (FALSE, FALSE, sizeof (guint64));
    priv->deps.signal_semaphore_values =
        g_array_new (FALSE, FALSE, sizeof (guint64));
  } else
#endif
  {
    priv->deps.signal_semaphores =
        g_array_new (FALSE, FALSE, sizeof (VkSemaphore));
    priv->deps.wait_semaphores =
        g_array_new (FALSE, FALSE, sizeof (VkSemaphore));
    priv->deps.wait_dst_stage_mask =
        g_array_new (FALSE, FALSE, sizeof (VkPipelineStageFlags));
  }

  G_OBJECT_CLASS (parent_class)->constructed (object);
}

static void
gst_vulkan_operation_finalize (GObject * object)
{
  GstVulkanOperationPrivate *priv = GET_PRIV (object);

  gst_vulkan_operation_reset (GST_VULKAN_OPERATION (object));

  g_clear_pointer (&priv->query_data, g_free);

  g_clear_pointer (&priv->deps.signal_semaphores, g_array_unref);
  g_clear_pointer (&priv->deps.wait_semaphores, g_array_unref);
  g_clear_pointer (&priv->deps.semaphores, g_ptr_array_unref);

  g_clear_pointer (&priv->deps.wait_dst_stage_mask, g_array_unref);
  g_clear_pointer (&priv->deps.wait_semaphore_values, g_array_unref);
  g_clear_pointer (&priv->deps.signal_semaphore_values, g_array_unref);

  if (priv->query_pool) {
    vkDestroyQueryPool (priv->cmd_pool->queue->device->device, priv->query_pool,
        NULL);
    priv->query_pool = VK_NULL_HANDLE;
  }

  gst_clear_object (&priv->trash_list);
  gst_clear_object (&priv->cmd_pool);
  gst_clear_object (&priv->barriers);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gst_vulkan_operation_init (GstVulkanOperation * self)
{
  GstVulkanOperationPrivate *priv = GET_PRIV (self);

  priv->trash_list = gst_vulkan_trash_fence_list_new ();

  priv->deps.semaphores =
      g_ptr_array_new_with_free_func ((GDestroyNotify) gst_vulkan_handle_unref);
}

static void
gst_vulkan_operation_class_init (GstVulkanOperationClass * klass)
{
  GObjectClass *gobject_class = (GObjectClass *) klass;

  gobject_class->set_property = gst_vulkan_operation_set_property;
  gobject_class->get_property = gst_vulkan_operation_get_property;
  gobject_class->constructed = gst_vulkan_operation_constructed;
  gobject_class->finalize = gst_vulkan_operation_finalize;

  g_properties[PROP_COMMAND_POOL] =
      g_param_spec_object ("command-pool", "GstVulkanCommandPool",
      "Vulkan Command Pool", GST_TYPE_VULKAN_COMMAND_POOL,
      G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS);

  g_object_class_install_properties (gobject_class, N_PROPERTIES, g_properties);
}

/**
 * gst_vulkan_operation_get_command_pool:
 * @self: a #GstVulkanOperation
 *
 * Returns: (transfer none): the #GstVulkanCommandPool @self was created with
 *
 * Since: 1.30
 */
GstVulkanCommandPool *
gst_vulkan_operation_get_command_pool (GstVulkanOperation * self)
{
  GstVulkanOperationPrivate *priv = GET_PRIV (self);

  return priv->cmd_pool;
}

/**
 * gst_vulkan_operation_get_last_fence:
 * @self: a #GstVulkanOperation
 *
 * Note: gst_vulkan_operation_reset() will clear the last submitted fence.
 *
 * Returns: (transfer full): the last successfully submitted fence or an always signaled fence.
 *
 * Since: 1.30
 */
GstVulkanFence *
gst_vulkan_operation_get_last_fence (GstVulkanOperation * self)
{
  GstVulkanFence *ret;

  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), NULL);

  GstVulkanOperationPrivate *priv = GET_PRIV (self);

  GST_OBJECT_LOCK (self);
  if (priv->last_fence)
    ret = gst_vulkan_fence_ref (priv->last_fence);
  else
    ret = gst_vulkan_fence_new_always_signalled (priv->cmd_pool->queue->device);
  GST_OBJECT_UNLOCK (self);

  return ret;
}

/**
 * gst_vulkan_operation_get_trash_list:
 * @self: a #GstVulkanOperation
 *
 * Returns: (transfer none): the #GstVulkanTrashList used by this #GstVulkanOperation.
 *
 * Since: 1.30
 */
GstVulkanTrashList *
gst_vulkan_operation_get_trash_list (GstVulkanOperation * self)
{
  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), NULL);

  GstVulkanOperationPrivate *priv = GET_PRIV (self);
  return priv->trash_list;
}

/**
 * gst_vulkan_operation_get_barriers:
 * @self: a #GstVulkanOperation
 *
 * Returns: (transfer none): the #GstVulkanBarrierState used by this #GstVulkanOperation.
 *
 * Since: 1.30
 */
GstVulkanBarrierState *
gst_vulkan_operation_get_barriers (GstVulkanOperation * self)
{
  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), NULL);

  GstVulkanOperationPrivate *priv = GET_PRIV (self);
  return priv->barriers;
}

/**
 * gst_vulkan_operation_reset:
 * @self: a #GstVulkanOperation
 *
 * Resets the operation to a clean state.
 *
 * If it is called between gst_vulkan_operation_begin() and
 * gst_vulkan_operation_end(), the command buffer lock, taken by the former,
 * is released.
 */
void
gst_vulkan_operation_reset (GstVulkanOperation * self)
{
  GstVulkanOperationPrivate *priv;

  g_return_if_fail (GST_IS_VULKAN_OPERATION (self));

  priv = GET_PRIV (self);

  priv->op_submitted = FALSE;

  if (self->cmd_buf) {
    gst_vulkan_command_buffer_unlock (self->cmd_buf);
    gst_clear_vulkan_command_buffer (&self->cmd_buf);
  }

  gst_vulkan_operation_discard_dependencies (self);

  gst_vulkan_trash_list_wait (priv->trash_list, G_MAXUINT64);
  gst_vulkan_trash_list_gc (priv->trash_list);
  gst_clear_mini_object ((GstMiniObject **) & priv->last_fence);
}

/**
 * gst_vulkan_operation_begin:
 * @self: a #GstVulkanOperation
 * @error: a #GError
 *
 * See also: gst_vulkan_operation_end() and gst_vulkan_operation_reset()
 *
 * Attempts to set the operation ready to work. It instantiates the common
 * command buffer in @self and calls vkBeginCommandBuffer.
 *
 * The command buffer is locked for recording when this function succeeds, and
 * it is unlocked by gst_vulkan_operation_end() or gst_vulkan_operation_reset(),
 * therefore every successful call to this function must be followed by either
 * of them.
 *
 * After calling this function you can register commands in the command buffer,
 * and finally call gst_vulkan_operation_end(). gst_vulkan_operation_reset() is
 * called internally if something failed.
 *
 * Returns: whether the operation started. It might fill @error.
 */
gboolean
gst_vulkan_operation_begin (GstVulkanOperation * self, GError ** error)
{
  GstVulkanOperationPrivate *priv;
  VkCommandBufferBeginInfo cmd_buf_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
    .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
  };
  VkResult err;

  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);

  priv = GET_PRIV (self);

  GST_OBJECT_LOCK (self);
  if (self->cmd_buf) {
    /* already locked for recording */
    GST_OBJECT_UNLOCK (self);
    return TRUE;
  }

  if (!(self->cmd_buf = gst_vulkan_command_pool_create (priv->cmd_pool, error))) {
    GST_OBJECT_UNLOCK (self);
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_INITIALIZATION_FAILED,
        "Instantiate of command buffer failed");
    return FALSE;
  }
  GST_OBJECT_UNLOCK (self);

  gst_vulkan_command_buffer_lock (self->cmd_buf);

  err = vkBeginCommandBuffer (self->cmd_buf->cmd, &cmd_buf_info);
  if (gst_vulkan_error_to_g_error (err, error, "vkBeginCommandBuffer") < 0)
    goto error;

  if (priv->query_pool)
    vkCmdResetQueryPool (self->cmd_buf->cmd, priv->query_pool, 0, 1);

  return TRUE;

error:
  {
    gst_vulkan_operation_reset (self);
    return FALSE;
  }
}

static gboolean
gst_vulkan_operation_submit2 (GstVulkanOperation * self, GstVulkanFence * fence,
    GError ** error)
{
#if defined(VK_KHR_synchronization2)
  GstVulkanOperationPrivate *priv = GET_PRIV (self);
  VkCommandBufferSubmitInfoKHR cmd_buf_info;
  VkSubmitInfo2KHR submit_info;
  VkResult err;

  /* *INDENT-OFF* */
  cmd_buf_info = (VkCommandBufferSubmitInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO_KHR,
    .commandBuffer = self->cmd_buf->cmd,
  };

  submit_info = (VkSubmitInfo2KHR) {
    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2_KHR,
    .pCommandBufferInfos = &cmd_buf_info,
    .commandBufferInfoCount = 1,
    .pWaitSemaphoreInfos = priv->deps.wait_semaphores ?
        (const VkSemaphoreSubmitInfoKHR *) priv->deps.wait_semaphores->data : NULL,
    .waitSemaphoreInfoCount = priv->deps.wait_semaphores ?
        priv->deps.wait_semaphores->len : 0,
    .pSignalSemaphoreInfos = priv->deps.signal_semaphores ?
        (const VkSemaphoreSubmitInfoKHR *) priv->deps.signal_semaphores->data : NULL,
    .signalSemaphoreInfoCount = priv->deps.signal_semaphores ?
        priv->deps.signal_semaphores->len : 0,
  };
  /* *INDENT-ON* */

  gst_vulkan_queue_submit_lock (priv->cmd_pool->queue);
  err = priv->QueueSubmit2 (priv->cmd_pool->queue->queue, 1, &submit_info,
      GST_VULKAN_FENCE_FENCE (fence));
  gst_vulkan_queue_submit_unlock (priv->cmd_pool->queue);

  if (gst_vulkan_error_to_g_error (err, error, "vkQueueSubmit2KHR") < 0)
    goto error;

  return TRUE;

error:
#endif
  return FALSE;
}

static gboolean
gst_vulkan_operation_submit1 (GstVulkanOperation * self, GstVulkanFence * fence,
    GError ** error)
{
  GstVulkanOperationPrivate *priv = GET_PRIV (self);
#if defined(VK_KHR_timeline_semaphore)
  VkTimelineSemaphoreSubmitInfoKHR semaphore_submit_info;
#endif
  gpointer pnext = NULL;
  VkSubmitInfo submit_info;
  VkResult err;

  /* *INDENT-OFF* */
#if defined(VK_KHR_timeline_semaphore)
  if (priv->has_timeline) {
    semaphore_submit_info = (VkTimelineSemaphoreSubmitInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO_KHR,
      .waitSemaphoreValueCount = priv->deps.wait_semaphore_values ?
         priv->deps.wait_semaphore_values->len : 0,
      .pWaitSemaphoreValues = priv->deps.wait_semaphore_values ?
          (const guint64 *) priv->deps.wait_semaphore_values->data : NULL,
      .signalSemaphoreValueCount = priv->deps.signal_semaphore_values ?
          priv->deps.signal_semaphore_values->len : 0,
      .pSignalSemaphoreValues = priv->deps.signal_semaphore_values ?
          (const guint64 *) priv->deps.signal_semaphore_values->data : NULL,
    };

    pnext = &semaphore_submit_info;
  }
#endif

  submit_info = (VkSubmitInfo) {
    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
    .pNext = pnext,
    .commandBufferCount = 1,
    .pCommandBuffers = &self->cmd_buf->cmd,
    .pWaitSemaphores = priv->deps.wait_semaphores ?
        (const VkSemaphore *) priv->deps.wait_semaphores->data : NULL,
    .waitSemaphoreCount = priv->deps.wait_semaphores ?
        priv->deps.wait_semaphores->len : 0,
    .pSignalSemaphores = priv->deps.signal_semaphores ?
        (const VkSemaphore *) priv->deps.signal_semaphores->data : NULL,
    .signalSemaphoreCount = priv->deps.signal_semaphores ?
        priv->deps.signal_semaphores->len : 0,
    .pWaitDstStageMask = priv->deps.wait_dst_stage_mask ?
        (const VkPipelineStageFlags *)
        priv->deps.wait_dst_stage_mask->data : NULL,
  };
  /* *INDENT-ON* */

  g_assert (submit_info.waitSemaphoreCount ==
      (priv->deps.wait_dst_stage_mask ? priv->deps.
          wait_dst_stage_mask->len : 0));

#if defined(VK_KHR_timeline_semaphore)
  if (priv->has_timeline) {
    g_assert (submit_info.waitSemaphoreCount ==
        semaphore_submit_info.waitSemaphoreValueCount);
    g_assert (submit_info.signalSemaphoreCount ==
        semaphore_submit_info.signalSemaphoreValueCount);
  }
#endif

  gst_vulkan_queue_submit_lock (priv->cmd_pool->queue);
  err = vkQueueSubmit (priv->cmd_pool->queue->queue, 1, &submit_info,
      GST_VULKAN_FENCE_FENCE (fence));
  gst_vulkan_queue_submit_unlock (priv->cmd_pool->queue);

  if (gst_vulkan_error_to_g_error (err, error, "vkQueueSubmit") < 0)
    return FALSE;

  return TRUE;
}

struct TrashListFence
{
  GstVulkanTrashList *trash_list;
  GstVulkanFence *fence;
};

static void
add_mini_object_to_trash_list (GstMiniObject * obj,
    struct TrashListFence *udata)
{
  gst_vulkan_trash_list_add (udata->trash_list,
      gst_vulkan_trash_list_acquire (udata->trash_list, udata->fence,
          gst_vulkan_trash_mini_object_unref, gst_mini_object_ref (obj)));
}

/**
 * gst_vulkan_operation_end:
 * @self: a #GstVulkanOperation
 * @error: a #GError
 *
 * See also: gst_vulkan_operation_begin() and gst_vulkan_operation_reset()
 *
 * It calls vkEndCommandBuffer, and later either vkQueueSubmit or
 * vkQueueSubmit2KHR filling up the semaphores from images declared as
 * dependencies.
 *
 * You have called gst_vulkan_operation_begin() before.
 * gst_vulkan_operation_reset() is called internally if something fails
 *
 * If it succeeds, the command buffer is unlocked and handed to the trash list
 * of @self, when the associated fence is signalled.
 *
 * Returns: whether the operation failed. It might fill @error.
 */
gboolean
gst_vulkan_operation_end (GstVulkanOperation * self, GError ** error)
{
  GstVulkanOperationPrivate *priv;
  GstVulkanFence *fence;
  GstVulkanDevice *device;
  VkResult err;

  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);

  if (!self->cmd_buf) {
    GST_INFO_OBJECT (self, "Cannot end operation without begin it");
    return FALSE;
  }

  priv = GET_PRIV (self);

  device = priv->cmd_pool->queue->device;
  fence = gst_vulkan_device_create_fence (device, error);
  if (!fence)
    goto error;

  /* the command buffer is locked since gst_vulkan_operation_begin(); it is
   * unlocked when it is handed to the trash list, below */
  err = vkEndCommandBuffer (self->cmd_buf->cmd);
  if (gst_vulkan_error_to_g_error (err, error, "vkEndCommandBuffer") < 0)
    goto error;

  GST_OBJECT_LOCK (self);

  gpointer barrier_lock = gst_vulkan_barrier_state_lock (priv->barriers);
  if (!gst_vulkan_barrier_state_commit (priv->barriers, barrier_lock)) {
    gst_vulkan_error_to_g_error (VK_ERROR_OUT_OF_DATE_KHR, error,
        "barrier update failed");
    goto bail;
  }

  if (priv->has_sync2) {
    if (!gst_vulkan_operation_submit2 (self, fence, error)) {
      gst_vulkan_barrier_state_rollback (priv->barriers, barrier_lock);
      goto bail;
    }
  } else if (!gst_vulkan_operation_submit1 (self, fence, error)) {
    gst_vulkan_barrier_state_rollback (priv->barriers, barrier_lock);
    goto bail;
  }
  struct TrashListFence tlf = {
    .trash_list = priv->trash_list,
    .fence = fence,
  };
  gst_vulkan_barrier_state_foreach_image_unlocked (priv->barriers, barrier_lock,
      (GstVulkanBarrierStateForEachImageFunc) add_mini_object_to_trash_list,
      &tlf);
  gst_vulkan_barrier_state_foreach_buffer_unlocked (priv->barriers,
      barrier_lock,
      (GstVulkanBarrierStateForEachBufferFunc) add_mini_object_to_trash_list,
      &tlf);
  gst_vulkan_barrier_state_foreach_timeline_semaphore_unlocked (priv->barriers,
      barrier_lock, (GstVulkanBarrierStateForEachTimelineSemaphoreFunc)
      add_mini_object_to_trash_list, &tlf);
  gst_vulkan_barrier_state_unlock (priv->barriers, barrier_lock);

  gst_vulkan_trash_list_add (priv->trash_list,
      gst_vulkan_trash_list_acquire (priv->trash_list, fence,
          gst_vulkan_trash_mini_object_unref,
          GST_MINI_OBJECT_CAST (self->cmd_buf)));
  gst_vulkan_command_buffer_unlock (self->cmd_buf);
  self->cmd_buf = NULL;

  for (gsize i = 0; i < priv->deps.semaphores->len; i++) {
    GstVulkanHandle *semaphore = g_ptr_array_index (priv->deps.semaphores, i);

    gst_vulkan_trash_list_add (priv->trash_list,
        gst_vulkan_trash_list_acquire (priv->trash_list, fence,
            gst_vulkan_trash_mini_object_unref,
            GST_MINI_OBJECT_CAST (gst_vulkan_handle_ref (semaphore))));
  }

  priv->op_submitted = TRUE;
  gst_mini_object_take ((GstMiniObject **) & priv->last_fence,
      (GstMiniObject *) fence);
  fence = NULL;

  GST_OBJECT_UNLOCK (self);

  gst_vulkan_trash_list_gc (priv->trash_list);

  gst_vulkan_operation_discard_dependencies (self);

  return TRUE;

bail:
  gst_vulkan_barrier_state_unlock (priv->barriers, barrier_lock);
  GST_OBJECT_UNLOCK (self);
  gst_vulkan_fence_unref (fence);
  gst_vulkan_operation_reset (self);
  return FALSE;

error:
  {
    if (fence)
      gst_vulkan_fence_unref (fence);
    gst_vulkan_operation_reset (self);
    return FALSE;
  }
}

/**
 * gst_vulkan_operation_wait:
 * @self: a #GstVulkanOperation
 *
 * Waits for the operation's fence to signal.
 *
 * Returns: whether the operation succeed.
 */
gboolean
gst_vulkan_operation_wait (GstVulkanOperation * self)
{
  GstVulkanOperationPrivate *priv;
  gboolean ret;

  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);

  priv = GET_PRIV (self);
  ret = gst_vulkan_trash_list_wait (priv->trash_list, G_MAXUINT64);

  return ret;
}

/**
 * gst_vulkan_operation_update_frame:
 * @self: a #GstVulkanOperation
 * @frame: a Vulkan Image #GstBuffer to update after submit
 * @dst_stage: destination pipeline stage (VkPipelineStageFlags or
 *   VkPipelineStageFlags2)
 * @new_access: the new access flags (VkAccessFlags2 or VkAccessFlags)
 * @new_layout: the new VkImageLayout
 * @new_queue: (nullable): destination #GstVulkanQueue for a transfer of @frame
 *   ownership
 *
 * Add or update the internal list of the future state of @frame. This state
 * will be set after gst_vulkan_operation_end().
 *
 * This method is useful when new barriers are added to the array without using
 * gst_vulkan_operation_add_frame_barrier().
 */
void
gst_vulkan_operation_update_frame (GstVulkanOperation * self, GstBuffer * frame,
    guint64 dst_stage, guint64 new_access, VkImageLayout new_layout,
    GstVulkanQueue * new_queue)
{
  GstVulkanOperationPrivate *priv = GET_PRIV (self);

  g_return_if_fail (GST_IS_VULKAN_OPERATION (self));

  guint n_mems = gst_buffer_n_memory (frame);
  for (int i = 0; i < n_mems; i++) {
    GstMemory *mem = gst_buffer_peek_memory (frame, i);

    if (!gst_is_vulkan_image_memory (mem)) {
      GST_ERROR_OBJECT (self, "Memory %" GST_PTR_FORMAT
          " is not a Vulkan Image", mem);
      return;
    }

    gst_vulkan_barrier_state_update_image_barrier (priv->barriers,
        (GstVulkanImageMemory *) mem, dst_stage, new_access, new_layout,
        new_queue);
  }
}

/**
 * gst_vulkan_operation_add_frame_barrier:
 * @self: a #GstVulkanOperation
 * @frame: a Vulkan Image #GstBuffer
 * @src_stage: source pipeline stage (VkPipelineStageFlags or
 *   VkPipelineStageFlags2)
 * @dst_stage: destination pipeline stage (VkPipelineStageFlags or
 *   VkPipelineStageFlags2)
 * @new_access: the new access flags (VkAccessFlags2 or VkAccessFlags)
 * @new_layout: the new VkImageLayout
 * @new_queue: (nullable): destination #GstVulkanQueue for a transfer of @frame
 *   ownership
 *
 * See also: gst_vulkan_operation_update_frame()
 *
 * Adds an image memory barrier per memory in @frame with its future state. And
 * it updates the @frame barrier state by calling internally
 * gst_vulkan_operation_update_frame().
 *
 * Returns: whether the @frame barriers were appended
 */
gboolean
gst_vulkan_operation_add_frame_barrier (GstVulkanOperation * self,
    GstBuffer * frame, guint64 src_stage, guint64 dst_stage, guint64 new_access,
    VkImageLayout new_layout, GstVulkanQueue * new_queue)
{
  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);
  g_return_val_if_fail (GST_IS_BUFFER (frame), FALSE);

  GstVulkanOperationPrivate *priv = GET_PRIV (self);
  guint n_mems = gst_buffer_n_memory (frame);

  for (int i = 0; i < n_mems; i++) {
    GstMemory *mem = gst_buffer_peek_memory (frame, i);

    if (!gst_is_vulkan_image_memory (mem)) {
      GST_ERROR_OBJECT (self, "Memory %" GST_PTR_FORMAT
          " is not a Vulkan Image", mem);
      return FALSE;
    }

    if (!gst_vulkan_barrier_state_add_image_barrier (priv->barriers,
            (GstVulkanImageMemory *) mem, src_stage, dst_stage, new_access,
            new_layout, new_queue))
      return FALSE;
  }

  return TRUE;
}

/**
 * gst_vulkan_operation_add_dependency_frame:
 * @self: a #GstVulkanOperation
 * @frame: a Vulkan Image #GstBuffer
 * @wait_stage: pipeline stage to wait (VkPipelineStageFlags or
 *   VkPipelineStageFlags2)
 * @signal_stage: pipeline stage to signal (VkPipelineStageFlags or
 *   VkPipelineStageFlags2)
 *
 * Add @frame as an operation dependency by adding the timeline semaphores in
 * each memory of @frame into either the wait semaphore array. The signal array
 * hold the same semaphores but increasing their current value.
 *
 * Returns: whether the @frame was added as dependency.
 */
gboolean
gst_vulkan_operation_add_dependency_frame (GstVulkanOperation * self,
    GstBuffer * frame, guint64 wait_stage, guint64 signal_stage)
{
  GstVulkanOperationPrivate *priv;
  guint i;

  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);
  g_return_val_if_fail (GST_IS_BUFFER (frame), FALSE);

  priv = GET_PRIV (self);

  GST_OBJECT_LOCK (self);
#if defined(VK_KHR_timeline_semaphore)
#if defined(VK_KHR_synchronization2)
  if (priv->has_sync2 && priv->has_timeline) {
    guint n_mems = gst_buffer_n_memory (frame);
    guint64 *semaphore_values = g_alloca0 (sizeof (guint64) * n_mems);
    for (i = 0; i < n_mems; i++) {
      GstMemory *mem = gst_buffer_peek_memory (frame, i);

      if (!gst_is_vulkan_image_memory (mem)) {
        GST_OBJECT_UNLOCK (self);
        GST_ERROR_OBJECT (self, "Memory %" GST_PTR_FORMAT
            " is not a Vulkan Image", mem);
        return FALSE;
      }

      GstVulkanImageMemory *vkmem = (GstVulkanImageMemory *) mem;

      if (!vkmem->timeline_semaphore)
        break;

      gst_vulkan_timeline_semaphore_lock (vkmem->timeline_semaphore);
      guint64 old_value =
          gst_vulkan_timeline_semaphore_peek_unlocked
          (vkmem->timeline_semaphore);
      gst_vulkan_timeline_semaphore_unlock (vkmem->timeline_semaphore);

      if (!gst_vulkan_barrier_state_update_timeline_semaphore
          (priv->barriers, vkmem->timeline_semaphore, old_value + 1)) {
        GST_OBJECT_UNLOCK (self);
        return FALSE;
      }

      semaphore_values[i] = old_value;
    }

    for (i = 0; i < n_mems; i++) {
      GstMemory *mem = gst_buffer_peek_memory (frame, i);
      GstVulkanImageMemory *vkmem = (GstVulkanImageMemory *) mem;

      if (!vkmem->timeline_semaphore)
        break;

      /* *INDENT-OFF* */
      g_array_append_vals (priv->deps.wait_semaphores, &(VkSemaphoreSubmitInfoKHR) {
          .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO_KHR,
          .semaphore = vkmem->timeline_semaphore->semaphore->handle,
          .value = semaphore_values[i],
          .stageMask = wait_stage,
        }, 1);
      g_array_append_vals (priv->deps.signal_semaphores, &(VkSemaphoreSubmitInfoKHR) {
          .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO_KHR,
          .semaphore = vkmem->timeline_semaphore->semaphore->handle,
          .value = semaphore_values[i] + 1,
          .stageMask = signal_stage,
        }, 1);
      /* *INDENT-ON* */
    }

    GST_OBJECT_UNLOCK (self);
    return TRUE;
  }
#endif /* synchronization2 */
  if (priv->has_timeline && wait_stage <= G_MAXUINT32) {
    guint n_mems = gst_buffer_n_memory (frame);
    guint64 *semaphore_values = g_alloca0 (sizeof (guint64) * n_mems);
    for (i = 0; i < n_mems; i++) {
      GstMemory *mem = gst_buffer_peek_memory (frame, i);

      if (!gst_is_vulkan_image_memory (mem)) {
        GST_OBJECT_UNLOCK (self);
        GST_ERROR_OBJECT (self, "Memory %" GST_PTR_FORMAT
            " is not a Vulkan Image", mem);
        return FALSE;
      }

      GstVulkanImageMemory *vkmem = (GstVulkanImageMemory *) mem;

      if (!vkmem->timeline_semaphore)
        break;

      gst_vulkan_timeline_semaphore_lock (vkmem->timeline_semaphore);
      guint64 old_value =
          gst_vulkan_timeline_semaphore_peek_unlocked
          (vkmem->timeline_semaphore);
      gst_vulkan_timeline_semaphore_unlock (vkmem->timeline_semaphore);

      if (!gst_vulkan_barrier_state_update_timeline_semaphore
          (priv->barriers, vkmem->timeline_semaphore, old_value + 1)) {
        GST_OBJECT_UNLOCK (self);
        return FALSE;
      }

      semaphore_values[i] = old_value;
    }

    for (i = 0; i < n_mems; i++) {
      GstMemory *mem = gst_buffer_peek_memory (frame, i);
      VkPipelineStageFlags wait_stage1 = (VkPipelineStageFlags) wait_stage;

      if (!gst_is_vulkan_image_memory (mem)) {
        GST_OBJECT_UNLOCK (self);
        GST_ERROR_OBJECT (self, "Memory %" GST_PTR_FORMAT
            " is not a Vulkan Image", mem);
        return FALSE;
      }

      GstVulkanImageMemory *vkmem = (GstVulkanImageMemory *) mem;
      if (!vkmem->timeline_semaphore)
        break;

      g_array_append_val (priv->deps.wait_semaphores,
          vkmem->timeline_semaphore->semaphore->handle);
      g_array_append_val (priv->deps.signal_semaphores,
          vkmem->timeline_semaphore->semaphore->handle);
      g_array_append_val (priv->deps.wait_semaphore_values,
          semaphore_values[i]);
      guint64 signal_value = semaphore_values[i] + 1;
      g_array_append_val (priv->deps.signal_semaphore_values, signal_value);
      g_array_append_val (priv->deps.wait_dst_stage_mask, wait_stage1);
    }

    GST_OBJECT_UNLOCK (self);
    return TRUE;
  }

  GST_OBJECT_UNLOCK (self);
#endif /* timeline semaphore */

  return TRUE;
}

/**
 * gst_vulkan_operation_add_wait_semaphore:
 * @self: a #GstVulkanOperation
 * @semaphore: (transfer full): a semaphore
 * @stage: source pipeline stage (VkPipelineStageFlags or VkPipelineStageFlags2)
 *
 * Adds @semaphore to the list of semaphores waited on in vkQueueSubmit/2.
 *
 * Since: 1.30
 */
void
gst_vulkan_operation_add_wait_semaphore (GstVulkanOperation * self,
    GstVulkanHandle * semaphore, guint64 stage)
{
  GstVulkanOperationPrivate *priv;

  g_return_if_fail (GST_IS_VULKAN_OPERATION (self));
  g_return_if_fail (semaphore->type == GST_VULKAN_HANDLE_TYPE_SEMAPHORE);

  GST_OBJECT_LOCK (self);

  priv = GET_PRIV (self);

#if defined(VK_KHR_timeline_semaphore)
#if defined(VK_KHR_synchronization2)
  if (priv->has_sync2 && priv->has_timeline) {
    g_array_append_vals (priv->deps.wait_semaphores, &(VkSemaphoreSubmitInfoKHR) {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO_KHR,.semaphore =
          semaphore->handle,.stageMask = stage,}
        , 1);
  } else
#endif /* synchronization2 */
#endif /* timeline semaphore */
  {
    /* Legacy submission cannot represent stage2-only bits. Waiting at all
     * commands is a conservative fallback for those stages. */
    VkPipelineStageFlags stage1 = stage <= G_MAXUINT32 ?
        (VkPipelineStageFlags) stage : VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;

    g_array_append_val (priv->deps.wait_semaphores, semaphore->handle);
    g_array_append_val (priv->deps.wait_dst_stage_mask, stage1);
#if defined(VK_KHR_timeline_semaphore)
    if (priv->has_timeline) {
      /* Required in the array, but ignored for binary semaphores. */
      guint64 value = 0;
      g_array_append_val (priv->deps.wait_semaphore_values, value);
    }
#endif
  }

  g_ptr_array_add (priv->deps.semaphores, semaphore);

  GST_OBJECT_UNLOCK (self);
}

/**
 * gst_vulkan_operation_add_signal_semaphore:
 * @self: a #GstVulkanOperation
 * @semaphore: (transfer full): a semaphore
 * @stage: destination pipeline stage (VkPipelineStageFlags or VkPipelineStageFlags2)
 *
 * Adds @semaphore to the list of semaphores signalled by vkQueueSubmit/2.
 *
 * Since: 1.30
 */
void
gst_vulkan_operation_add_signal_semaphore (GstVulkanOperation * self,
    GstVulkanHandle * semaphore, guint64 stage)
{
  GstVulkanOperationPrivate *priv;

  g_return_if_fail (GST_IS_VULKAN_OPERATION (self));
  g_return_if_fail (semaphore->type == GST_VULKAN_HANDLE_TYPE_SEMAPHORE);

  priv = GET_PRIV (self);

  GST_OBJECT_LOCK (self);

#if defined(VK_KHR_timeline_semaphore)
#if defined(VK_KHR_synchronization2)
  if (priv->has_sync2 && priv->has_timeline) {
    g_array_append_vals (priv->deps.signal_semaphores,
        &(VkSemaphoreSubmitInfoKHR) {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO_KHR,.semaphore =
          semaphore->handle,.stageMask = stage,}
        , 1);
  } else
#endif /* synchronization2 */
  if (priv->has_timeline) {
    /* Keep values aligned with handles; binary semaphore values are ignored. */
    guint64 value = 0;
    g_array_append_val (priv->deps.signal_semaphores, semaphore->handle);
    g_array_append_val (priv->deps.signal_semaphore_values, value);
  } else
#endif /* timeline semaphore */
  {
    g_array_append_val (priv->deps.signal_semaphores, semaphore->handle);
  }

  g_ptr_array_add (priv->deps.semaphores, semaphore);

  GST_OBJECT_UNLOCK (self);
}

/**
 * gst_vulkan_operation_discard_dependencies:
 * @self: a #GstVulkanOperation
 *
 * Discards barriers, and all the semaphore arrays populated by
 * gst_vulkan_operation_add_dependency_frame().
 */
void
gst_vulkan_operation_discard_dependencies (GstVulkanOperation * self)
{
  GstVulkanOperationPrivate *priv;

  g_return_if_fail (GST_IS_VULKAN_OPERATION (self));

  priv = GET_PRIV (self);

  GST_OBJECT_LOCK (self);
  gst_vulkan_barrier_state_reset (priv->barriers);

  g_array_set_size (priv->deps.signal_semaphores, 0);
  g_array_set_size (priv->deps.wait_semaphores, 0);
  g_ptr_array_set_size (priv->deps.semaphores, 0);

  if (priv->deps.wait_dst_stage_mask)
    g_array_set_size (priv->deps.wait_dst_stage_mask, 0);
  if (priv->deps.wait_semaphore_values)
    g_array_set_size (priv->deps.wait_semaphore_values, 0);
  if (priv->deps.signal_semaphore_values)
    g_array_set_size (priv->deps.signal_semaphore_values, 0);

  GST_OBJECT_UNLOCK (self);
}

#if defined(VK_KHR_video_queue)
static inline gboolean
_query_type_is_video (VkQueryType query_type)
{
  if (query_type == VK_QUERY_TYPE_RESULT_STATUS_ONLY_KHR)
    return TRUE;
# if defined(VK_KHR_video_encode_queue)
  if (query_type == VK_QUERY_TYPE_VIDEO_ENCODE_FEEDBACK_KHR)
    return TRUE;
# endif
  return FALSE;
}
#endif /* defined(VK_KHR_video_queue) */

/**
 * gst_vulkan_operation_enable_query:
 * @self: a #GstVulkanOperation
 * @query_type: (type guint32): the VkQueryType to enable
 * @n_queries: number of queries to enable
 * @pnext: the structure pointer to use as pNext
 * @error: a #GError
 *
 * Tries to enable the query pool for the current operation.
 *
 * Returns: whether the query pool was enabled. It might populate @error in case
 *    of error.
 *
 * Since: 1.24
 */
gboolean
gst_vulkan_operation_enable_query (GstVulkanOperation * self,
    VkQueryType query_type, guint n_queries, gpointer pnext, GError ** error)
{
  GstVulkanOperationPrivate *priv;
  VkQueryPoolCreateInfo query_pool_info = {
    .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
    .pNext = pnext,
    .queryType = query_type,
    .queryCount = n_queries,
  };
  VkResult res;
  size_t stride = 0;

  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);
  g_return_val_if_fail (n_queries > 0, FALSE);

  priv = GET_PRIV (self);

  if (priv->query_pool)
    return TRUE;

#if defined(VK_KHR_video_queue)
  {
    guint32 queue_family = priv->cmd_pool->queue->family;
    GstVulkanPhysicalDevice *device =
        priv->cmd_pool->queue->device->physical_device;

    /*
     * The VK_QUERY_TYPE_RESULT_STATUS_ONLY_KHR can be optional, so .query_result_status
     * can be FALSE, see AMD's case.
     * vkCreateQueryPool needs to be called when the query is
     * VK_QUERY_TYPE_VIDEO_ENCODE_FEEDBACK_KHR to enable it anyway.
     */
    if (!device->queue_family_ops[queue_family].query_result_status &&
        query_type == VK_QUERY_TYPE_RESULT_STATUS_ONLY_KHR) {
      g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_FEATURE_NOT_PRESENT,
          "Queue %" GST_PTR_FORMAT
          " doesn't support result status query operations",
          priv->cmd_pool->queue);
      return FALSE;
    }

    priv->use_inline_query = (_query_type_is_video (query_type)
        && priv->has_video && priv->has_video_maintenance1
        && (vk_find_struct (pnext,
                VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR) != NULL));
  }
#endif

  res = vkCreateQueryPool (priv->cmd_pool->queue->device->device,
      &query_pool_info, NULL, &priv->query_pool);
  if (gst_vulkan_error_to_g_error (res, error,
          "vkCreateQueryPool") != VK_SUCCESS)
    return FALSE;

  priv->query_type = query_type;
  priv->n_queries = n_queries;

  /* @TODO:
   * + support 64bit
   * + result support other structures besides a guint32 array
   */
  switch (query_type) {
#if defined(VK_KHR_video_queue)
    case VK_QUERY_TYPE_RESULT_STATUS_ONLY_KHR:
      if (priv->has_video)
        stride = sizeof (guint32);
      break;
#endif
#if defined(VK_KHR_video_encode_queue)
    case VK_QUERY_TYPE_VIDEO_ENCODE_FEEDBACK_KHR:
      if (priv->has_video)
        stride = sizeof (GstVulkanEncodeQueryResult);
      break;
#endif
    default:
      break;
  }

  priv->query_data_size = n_queries * stride;
  priv->query_data_stride = stride;
  priv->query_data = g_malloc0 (priv->query_data_size);

  return TRUE;
}

/**
 * gst_vulkan_operation_get_query:
 * @self: a #GstVulkanOperation
 * @data: (out callee-allocates) (transfer none): result of all queries
 * @error: a #GError
 *
 * Gets the latest operation results of all the queries in @data. API users have
 * to parse the binary array of @data according of their needs (usually is a
 * guint32 array of size of n_query).
 *
 * Don't free @data.
 *
 * Returns: whether a status was fetched. If not, it might populate @error
 */
gboolean
gst_vulkan_operation_get_query (GstVulkanOperation * self, gpointer * result,
    GError ** error)
{
  GstVulkanOperationPrivate *priv;
  VkResult res;
  VkQueryResultFlagBits flags = 0;

  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);

  priv = GET_PRIV (self);
  if (!priv->query_pool || !priv->query_data || !priv->op_submitted)
    return TRUE;

#if defined(VK_KHR_video_queue)
  if (priv->has_video && _query_type_is_video (priv->query_type)) {
    flags |= VK_QUERY_RESULT_WITH_STATUS_BIT_KHR;
  }
#endif

  /* grab the results of all the queries */
  res = vkGetQueryPoolResults (priv->cmd_pool->queue->device->device,
      priv->query_pool, 0, priv->n_queries, priv->query_data_size,
      priv->query_data, priv->query_data_stride, flags);
  if (res != VK_SUCCESS && res != VK_NOT_READY) {
    gst_vulkan_error_to_g_error (res, error, "vkGetQueryPoolResults");
    return FALSE;
  }

  if (result)
    *result = priv->query_data;

  return TRUE;
}

/**
 * gst_vulkan_operation_begin_query:
 * @self: a #GstVulkanOperation
 * @base: a VkBaseInStructure base
 * @id: query id
 *
 * Begins a query operation with @id in the current command buffer. If video maintenance1 extension
 * is available the query will be recorded as a video inline query. If NULL is passed to @base,
 * the query will be recorded as a normal query anyway.
 *
 * Returns: whether the begin command was set
 *
 * Since: 1.26
 *
 */
gboolean
gst_vulkan_operation_begin_query (GstVulkanOperation * self,
    VkBaseInStructure * base, guint32 id)
{
  GstVulkanOperationPrivate *priv;

  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);

  priv = GET_PRIV (self);
  if (!priv->query_pool)
    return TRUE;

  if (!self->cmd_buf) {
    GST_INFO_OBJECT (self, "Cannot begin query without begin operation");
    return FALSE;
  }

#if defined(VK_KHR_video_maintenance1)
  if (priv->use_inline_query) {
    const void *next;

    g_return_val_if_fail (base, FALSE);

    /* A retry calls this again with the same base, whose pNext already points
     * at the inline query: keep the rest of the chain instead of linking the
     * inline query to itself. */
    if (base->pNext == (const VkBaseInStructure *) &priv->inline_query)
      next = priv->inline_query.pNext;
    else
      next = base->pNext;

    /* *INDENT-OFF* */
    priv->inline_query = (VkVideoInlineQueryInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_INLINE_QUERY_INFO_KHR,
      .pNext = next,
      .queryPool = priv->query_pool,
      .firstQuery = id,
      .queryCount = 1,
    };
    /* *INDENT-ON* */
    base->pNext = (VkBaseInStructure *) & priv->inline_query;

    return TRUE;
  }
#endif

  gst_vulkan_command_buffer_lock (self->cmd_buf);
  vkCmdBeginQuery (self->cmd_buf->cmd, priv->query_pool, id, 0);
  gst_vulkan_command_buffer_unlock (self->cmd_buf);

  return TRUE;
}

/**
 * gst_vulkan_operation_end_query:
 * @self: a #GstVulkanOperation
 * @id: query id
 *
 * Ends a query operation with @id in the current command buffer. A query with
 * @id has had started with gst_vulkan_operation_begin_query()
 *
 * Returns: whether the end command was set
 */
gboolean
gst_vulkan_operation_end_query (GstVulkanOperation * self, guint32 id)
{
  GstVulkanOperationPrivate *priv;

  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);

  priv = GET_PRIV (self);
  if (!priv->query_pool)
    return TRUE;

  if (!self->cmd_buf) {
    GST_INFO_OBJECT (self, "Cannot end query without begin operation");
    return FALSE;
  }

  if (priv->use_inline_query)
    return TRUE;

  gst_vulkan_command_buffer_lock (self->cmd_buf);
  vkCmdEndQuery (self->cmd_buf->cmd, priv->query_pool, id);
  gst_vulkan_command_buffer_unlock (self->cmd_buf);

  return TRUE;
}

/**
 * gst_vulkan_operation_use_sync2:
 * @self: a #GstVulkanOperation
 *
 * Returns: whether the operations are using synchronization2 extension.
 */
gboolean
gst_vulkan_operation_use_sync2 (GstVulkanOperation * self)
{
  g_return_val_if_fail (GST_IS_VULKAN_OPERATION (self), FALSE);

  return GET_PRIV (self)->has_sync2;
}

/**
 * gst_vulkan_operation_new:
 * @cmd_pool: a #GstVulkanCommandPool
 *
 * Returns: (transfer none): a newly allocated #GstVulkanOperation
 */
GstVulkanOperation *
gst_vulkan_operation_new (GstVulkanCommandPool * cmd_pool)
{
  GstVulkanOperation *self;

  g_return_val_if_fail (GST_IS_VULKAN_COMMAND_POOL (cmd_pool), NULL);

  self = g_object_new (GST_TYPE_VULKAN_OPERATION, "command-pool", cmd_pool,
      NULL);

  gst_object_ref_sink (self);

  return self;
}
