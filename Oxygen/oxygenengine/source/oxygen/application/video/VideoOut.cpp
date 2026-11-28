/*
*	Part of the Oxygen Engine / Sonic 3 A.I.R. software distribution.
*	Copyright (C) 2017-2026 by Eukaryot
*
*	Published under the GNU GPLv3 open source software license, see license.txt
*	or https://www.gnu.org/licenses/gpl-3.0.en.html
*/

#include "oxygen/pch.h"
#include "oxygen/rendering/utils/HdPlaneClip.h"
#include "oxygen/rendering/utils/HdLayerPolicy.h"
#include "oxygen/application/video/VideoOut.h"
#include "oxygen/application/Configuration.h"
#include "oxygen/application/Application.h"
#include "oxygen/drawing/opengl/OpenGLDrawer.h"
#include "oxygen/engine/EngineMain.h"
#include "oxygen/helper/Logging.h"
#include "oxygen/helper/JsonHelper.h"
#include "oxygen/helper/FileHelper.h"
#include "oxygen/rendering/Geometry.h"
#include "oxygen/rendering/RenderResources.h"
#include "oxygen/rendering/opengl/OpenGLRenderer.h"
#include "oxygen/rendering/software/SoftwareRenderer.h"
#include "oxygen/rendering/parts/RenderParts.h"
#include "oxygen/resources/FontCollection.h"
#include "oxygen/simulation/EmulatorInterface.h"
#include "oxygen/simulation/LogDisplay.h"
#include "oxygen/simulation/Simulation.h"


VideoOut::VideoOut() :
	mRenderResources(*new RenderResources())
{
	mGeometries.reserve(0x100);
}

VideoOut::~VideoOut()
{
	delete mRenderParts;
	delete &mRenderResources;
	delete mSoftwareRenderer;
#ifdef RMX_WITH_OPENGL_SUPPORT
	delete mOpenGLRenderer;
#endif
}

void VideoOut::startup()
{
	mGameResolution = Configuration::instance().mGameScreen;

	RMX_LOG_INFO("VideoOut: Setup of game screen");
	mGameScreenTexture.setupAsRenderTarget(mGameResolution);

	if (nullptr == mRenderParts)
	{
		RMX_LOG_INFO("VideoOut: Creating render parts");
		mRenderParts = new RenderParts();
	}

	createRenderer(false);
}

void VideoOut::shutdown()
{
	clearGeometries();
}

void VideoOut::reset()
{
	mRenderParts->reset();
	mActiveRenderer->reset();

	mFrameInterpolation.mUseInterpolationLastUpdate = false;
	mFrameInterpolation.mUseInterpolationThisUpdate = false;
	mDebugDrawRenderingRequested = false;
	mPreviouslyHadNewRenderItems = false;
}

void VideoOut::handleActiveModsChanged()
{
	// Better reset everything, as sprite references might have become invalid and should be removed
	reset();
}

void VideoOut::createRenderer(bool reset)
{
	setActiveRenderer(Configuration::instance().mRenderMethod == Configuration::RenderMethod::OPENGL_FULL, reset);
}

void VideoOut::destroyRenderer()
{
	SAFE_DELETE(mSoftwareRenderer);
#ifdef RMX_WITH_OPENGL_SUPPORT
	SAFE_DELETE(mOpenGLRenderer);
#endif
}

void VideoOut::setActiveRenderer(bool useOpenGLRenderer, bool reset)
{
	// Software rendering remains scale 1. No logical-size or simulation change.
	mRenderScale = useOpenGLRenderer ? Configuration::instance().mHdRenderScale : 1;
	mGameScreenTexture.setupAsRenderTarget(getRenderSize());
#ifdef RMX_WITH_OPENGL_SUPPORT
	if (useOpenGLRenderer)
	{
		if (nullptr == mOpenGLRenderer)
		{
			RMX_LOG_INFO("VideoOut: Creating OpenGL renderer");
			mOpenGLRenderer = new OpenGLRenderer(*mRenderParts, mGameScreenTexture);

			RMX_LOG_INFO("VideoOut: Renderer initialization");
			mOpenGLRenderer->initialize();
		}
		mActiveRenderer = mOpenGLRenderer;
	}
	else
#endif
	{
		if (nullptr == mSoftwareRenderer)
		{
			RMX_LOG_INFO("VideoOut: Creating software renderer");
			mSoftwareRenderer = new SoftwareRenderer(*mRenderParts, mGameScreenTexture);

			RMX_LOG_INFO("VideoOut: Renderer initialization");
			mSoftwareRenderer->initialize();
		}
		mActiveRenderer = mSoftwareRenderer;
	}

	if (reset)
	{
		mActiveRenderer->reset();
		mActiveRenderer->setGameResolution(mGameResolution);
	}
}

void VideoOut::setScreenSize(uint32 width, uint32 height)
{
	mGameResolution.x = width;
	mGameResolution.y = height;

	mGameScreenTexture.setupAsRenderTarget(getRenderSize());

	mActiveRenderer->setGameResolution(mGameResolution);

	// Render game screen again (this is particularly needed when switching from in-game Options back to the Pause Menu)
	mRequireGameScreenUpdate = true;
}

Vec2i VideoOut::getInterpolatedWorldSpaceOffset() const
{
	Vec2i offset = mRenderParts->getSpacesManager().getWorldSpaceOffset();
	if (mFrameInterpolation.mCurrentlyInterpolating)
	{
		const Vec2f interpolatedDifference = Vec2f(mLastWorldSpaceOffset - offset) * (1.0f - mFrameInterpolation.mInterFramePosition);
		offset += Vec2i(roundToInt(interpolatedDifference.x), roundToInt(interpolatedDifference.y));
	}
	return offset;
}

void VideoOut::preFrameUpdate()
{
	mRenderParts->preFrameUpdate();
	mLastWorldSpaceOffset = mRenderParts->getSpacesManager().getWorldSpaceOffset();

	// Skipped frames without rendering?
	if (mFrameState == FrameState::FRAME_READY)
	{
		// Processing of last frame (to avoid e.g. sprites rendered multiple times)
		RefreshParameters refreshParameters;
		refreshParameters.mSkipThisFrame = true;
		mRenderParts->refresh(refreshParameters);
	}

	mFrameState = FrameState::INSIDE_FRAME;
	mDebugDrawRenderingRequested = false;
}

void VideoOut::postFrameUpdate()
{
	mRenderParts->postFrameUpdate();

	// Signal for rendering
	mFrameState = FrameState::FRAME_READY;
	mLastFrameTicks = SDL_GetTicks();
	mFrameInterpolation.mUseInterpolationLastUpdate = mFrameInterpolation.mUseInterpolationThisUpdate;
	mFrameInterpolation.mUseInterpolationThisUpdate = true;		// Could be set differently, e.g. if we had a script binding to disable interpolation for an update
	mDebugDrawRenderingRequested = false;
}

void VideoOut::initAfterSaveStateLoad()
{
	mFrameState = FrameState::FRAME_READY;
	mLastFrameTicks = SDL_GetTicks();
	mFrameInterpolation.mUseInterpolationThisUpdate = false;
	mDebugDrawRenderingRequested = false;
}

void VideoOut::setInterFramePosition(float position)
{
	mFrameInterpolation.mInterFramePosition = position;
}

bool VideoOut::updateGameScreen()
{
	mFrameInterpolation.mCurrentlyInterpolating = (Configuration::instance().mFrameSync == Configuration::FrameSyncType::FRAME_INTERPOLATION && mFrameInterpolation.mUseInterpolationLastUpdate && mFrameInterpolation.mUseInterpolationThisUpdate);

	// Only render something if a frame simulation was completed in the meantime
	const bool hasNewSimulationFrame = (mFrameState == FrameState::FRAME_READY);
	if (!hasNewSimulationFrame && !mFrameInterpolation.mCurrentlyInterpolating && !mDebugDrawRenderingRequested && !mRequireGameScreenUpdate)
	{
		// No update
		return false;
	}

	mFrameState = FrameState::OUTSIDE_FRAME;
	mRequireGameScreenUpdate = false;

	RefreshParameters refreshParameters;
	refreshParameters.mSkipThisFrame = false;
	refreshParameters.mHasNewSimulationFrame = hasNewSimulationFrame;
	refreshParameters.mUsingFrameInterpolation = mFrameInterpolation.mCurrentlyInterpolating;
	refreshParameters.mInterFramePosition = mFrameInterpolation.mInterFramePosition;
	mRenderParts->refresh(refreshParameters);

	// Render a new image
	renderGameScreen();

	if (mHdCaptureRequested) { mHdCaptureRequested = false; captureHdLayers(); }

	// Game screen got updated
	return true;
}

void VideoOut::blurGameScreen()
{
#ifdef RMX_WITH_OPENGL_SUPPORT
	if (mActiveRenderer == mOpenGLRenderer)
	{
		mOpenGLRenderer->blurGameScreen();
	}
#endif
}

void VideoOut::toggleLayerRendering(int index)
{
	mRenderParts->mLayerRendering[index] = !mRenderParts->mLayerRendering[index];
}

std::string VideoOut::getLayerRenderingDebugString() const
{
	char string[10] = "basc BASC";
	for (int i = 0; i < 8; ++i)
	{
		if (!mRenderParts->mLayerRendering[i])
			string[i + i/4] = '-';
	}
	return string;
}

void VideoOut::getScreenshot(Bitmap& outBitmap)
{
	mGameScreenTexture.writeContentToBitmap(outBitmap);
}

void VideoOut::clearGeometries()
{
	for (Geometry* geometry : mGeometries)
	{
		mGeometryFactory.destroy(*geometry);
	}
	mGeometries.clear();

	// Regularly cleanup old cache items -- it's safe now that no geometry references a texture in there any more
	RenderResources::instance().mPrintedTextCache.regularCleanup();
}

void VideoOut::collectGeometries(std::vector<Geometry*>& geometries)
{
	// Add plane geometries
	{
		const PlaneManager& pm = mRenderParts->getPlaneManager();
		const Recti fullscreenRect(0, 0, mGameResolution.x, mGameResolution.y);

		static std::vector<PlaneManager::PlaneRect> planeRects;
		pm.getPlaneRects(planeRects, fullscreenRect);

		// Use the same camera interpolation as untagged WORLD sprites, avoiding boundary slivers.
		Recti hdExclusion = mHdInspectorMode == 0 ? pm.mHdExclusion : Recti(0,0,0,0);
		if (mFrameInterpolation.mCurrentlyInterpolating) {
			const Vec2i difference = mLastWorldSpaceOffset - mRenderParts->getSpacesManager().getWorldSpaceOffset();
			if (abs(difference.x) < 0x40 && abs(difference.y) < 0x40) {
				const Vec2f offset = Vec2f(difference) * (1.0f - mFrameInterpolation.mInterFramePosition);
				hdExclusion.x -= roundToInt(offset.x);
				hdExclusion.y -= roundToInt(offset.y);
			}
		}
		// Preserve each original plane's queue, scrolling and priority outside the HD window.
		auto addPlane = [&](const Recti& rect, int plane, bool priority, uint8 scroll, uint16 queue)
		{
			if (!hdlayer::plane(mHdInspectorMode, plane, priority)) return;
			hdplane::visible(rect, hdExclusion, plane, [&](const Recti& piece) {
				geometries.push_back(&mGeometryFactory.createPlaneGeometry(piece, plane, priority, scroll, queue));
			});
		};

		// Render default planes
		for (int pass = 0; pass < 2; ++pass)
		{
			const bool priorityFlag = (pass == 1);

			for (const PlaneManager::PlaneRect& planeRect : planeRects)
			{
				// Note that layer rendering flags and default plane enabled flags don't properly support differentiation between plane A and W - this needs a rework eventually
				const bool isPlaneB = (planeRect.mPlane == PlaneManager::PLANE_B);
				const int layerIndex = (isPlaneB ? 0 : 1) + (priorityFlag ? 4 : 0);
				const int defaultPlaneIndex = (isPlaneB ? 0 : 1) + (priorityFlag ? 2 : 0);

				if (mRenderParts->mLayerRendering[layerIndex] && pm.isDefaultPlaneEnabled(defaultPlaneIndex))
				{
					uint8 scrollOffsets = (uint8)planeRect.mPlane;
					int renderQueue;
					switch (planeRect.mPlane)
					{
						default:
						case PlaneManager::PLANE_B:  renderQueue = priorityFlag ? 0x3000 : 0x1000;  break;
						case PlaneManager::PLANE_A:  renderQueue = priorityFlag ? 0x4000 : 0x2000;  break;
						case PlaneManager::PLANE_W:  renderQueue = priorityFlag ? 0x4200 : 0x2200;  scrollOffsets = 0xff;  break;
					}

					addPlane(planeRect.mRect, planeRect.mPlane, priorityFlag, scrollOffsets, renderQueue);
				}
			}
		}

		// Render custom planes
		if (!pm.getCustomPlanes().empty())
		{
			for (const auto& customPlane : pm.getCustomPlanes())
			{
				addPlane(customPlane.mRect, customPlane.mSourcePlane & 0x03, (customPlane.mSourcePlane & 0x10) != 0, customPlane.mScrollOffsets, customPlane.mRenderQueue);
			}
		}
	}

	// Add render item geometries (sprites, texts, etc.)
	{
		SpriteManager& spriteManager = mRenderParts->getSpriteManager();
		const Vec2i worldSpaceOffset = mRenderParts->getSpacesManager().getWorldSpaceOffset();
		FontCollection& fontCollection = FontCollection::instance();

		for (int index = 0; index < RenderItem::NUM_LIFETIME_CONTEXTS; ++index)
		{
			const RenderItem::LifetimeContext lifetimeContext = (RenderItem::LifetimeContext)index;
			const std::vector<RenderItem*>& renderItems = spriteManager.getRenderItems(lifetimeContext);

			for (RenderItem* renderItem : renderItems)
			{
				switch (renderItem->getType())
				{
					case RenderItem::Type::RECTANGLE:
					{
						const renderitems::Rectangle& rectangle = static_cast<const renderitems::Rectangle&>(*renderItem);

						Color color = rectangle.mColor;
						if (rectangle.mUseGlobalComponentTint)
						{
							mRenderParts->getPaletteManager().applyGlobalComponentTint(color);
						}

						Geometry& geometry = mGeometryFactory.createRectGeometry(Recti(rectangle.mPosition, rectangle.mSize), color);
						geometry.mRenderQueue = rectangle.mRenderQueue;
						geometries.push_back(&geometry);
						break;
					}

					case RenderItem::Type::TEXT:
					{
						const renderitems::Text& text = static_cast<const renderitems::Text&>(*renderItem);

						Font* font = fontCollection.getFontByKey(text.mFontKeyHash);
						if (nullptr == font)
						{
							font = fontCollection.createFontByKey(text.mFontKeyString);
						}
						if (nullptr != font)
						{
							const PrintedTextCache::Key key(text.mFontKeyHash, text.mTextHash, (uint8)text.mSpacing);
							PrintedTextCache& cache = RenderResources::instance().mPrintedTextCache;
							PrintedTextCache::CacheItem* cacheItem = cache.getCacheItem(key);
							if (nullptr == cacheItem)
							{
								cacheItem = &cache.addCacheItem(key, *font, text.mTextString);
							}
							const Vec2i drawPosition = Font::applyAlignment(Recti(text.mPosition, Vec2i(0, 0)), cacheItem->mInnerRect, text.mAlignment);
							const Recti rect(drawPosition, cacheItem->mTexture.getSize());

							Color tintColor = text.mColor;
							Color addedColor = Color::TRANSPARENT;
							if (text.mUseGlobalComponentTint)
							{
								mRenderParts->getPaletteManager().applyGlobalComponentTint(tintColor, addedColor);
							}

							Geometry& geometry = mGeometryFactory.createTexturedRectGeometry(rect, cacheItem->mTexture, tintColor, addedColor);
							geometry.mRenderQueue = text.mRenderQueue;
							geometries.push_back(&geometry);
						}
						break;
					}

					case RenderItem::Type::VDP_SPRITE:
					case RenderItem::Type::PALETTE_SPRITE:
					case RenderItem::Type::COMPONENT_SPRITE:
					case RenderItem::Type::SPRITE_MASK:
					{
						renderitems::SpriteInfo& sprite = static_cast<renderitems::SpriteInfo&>(*renderItem);
						bool accept = true;
						if (!hdlayer::sprite(mHdInspectorMode, sprite.mHdScenery, sprite.mRenderQueue, sprite.mPriorityFlag)) continue;
						switch (renderItem->getType())
						{
							case RenderItem::Type::VDP_SPRITE:
							{
								accept = (mRenderParts->mLayerRendering[sprite.mPriorityFlag ? 6 : 2]);
								break;
							}

							case RenderItem::Type::PALETTE_SPRITE:
							case RenderItem::Type::COMPONENT_SPRITE:
							{
								accept = (mRenderParts->mLayerRendering[sprite.mPriorityFlag ? 7 : 3]);
								break;
							}

							default:
								// Accept everything else
								break;
						}

						if (accept)
						{
							sprite.mInterpolatedPosition = sprite.mPosition;
							if (mFrameInterpolation.mCurrentlyInterpolating)
							{
								Vec2i difference;
								if (sprite.mHasLastPosition)
								{
									difference = sprite.mLastPositionChange;
								}
								else if (sprite.mLogicalSpace == SpriteManager::Space::WORLD)
								{
									// Assume sprite is standing still in world space, i.e. moving entirely with camera
									difference = mLastWorldSpaceOffset - worldSpaceOffset;
								}
								else
								{
									// Assume sprite is standing still in screen space, i.e. not moving on the screen
								}

								if ((difference.x != 0 || difference.y != 0) && (abs(difference.x) < 0x40 && abs(difference.y) < 0x40))
								{
									const Vec2f interpolatedDifference = Vec2f(difference) * (1.0f - mFrameInterpolation.mInterFramePosition);
									sprite.mInterpolatedPosition -= Vec2i(roundToInt(interpolatedDifference.x), roundToInt(interpolatedDifference.y));
								}
							}

							SpriteGeometry& spriteGeometry = mGeometryFactory.createSpriteGeometry(sprite);
							spriteGeometry.mRenderQueue = sprite.mRenderQueue;
							geometries.push_back(&spriteGeometry);
						}
						break;
					}

					case RenderItem::Type::VIEWPORT:
					{
						const renderitems::Viewport& viewport = static_cast<const renderitems::Viewport&>(*renderItem);

						Geometry& geometry = mGeometryFactory.createViewportGeometry(Recti(viewport.mPosition, viewport.mSize));
						geometry.mRenderQueue = viewport.mRenderQueue;
						geometries.push_back(&geometry);
						break;
					}

					default:
						break;
				}
			}
		}
	}

	// Insert blur effect geometry at the right position
	if (Configuration::instance().mBackgroundBlur > 0)
	{
		constexpr uint16 BLUR_RENDER_QUEUE = 0x1800;

		// Anything there to blur at all?
		//  -> There might be no blurred background at all (e.g. in S3K Sky Sanctuary upper levels)
		bool blurNeeded = false;
		for (const Geometry* geometry : geometries)
		{
			if (geometry->mRenderQueue < BLUR_RENDER_QUEUE)
			{
				blurNeeded = true;
				break;
			}
		}

		if (blurNeeded)
		{
			Geometry& geometry = mGeometryFactory.createEffectBlurGeometry(Configuration::instance().mBackgroundBlur);
			geometry.mRenderQueue = BLUR_RENDER_QUEUE - 1;
			geometries.push_back(&geometry);
		}
	}

	// Sort everything by render queue
	if (Configuration::instance().mHdProofImage)
	{
		if (!mHdProofTextureAttempted)
		{
			mHdProofTextureAttempted = true;
			FileHelper::loadTexture(mHdProofTexture, L"hd-proof/jungle-v2.png");
		}
		if (mHdProofTexture.getSize() == Vec2i(1024, 1024))
		{
			// Review card only: 1024 source texels span 128 logical units.
			// This does not replace a ROM chunk or provide authored collision.
			auto& viewport = mGeometryFactory.createViewportGeometry(Recti(0, 0, mGameResolution.x, mGameResolution.y));
			viewport.mRenderQueue = 0xfe00;
			geometries.push_back(&viewport);
			auto& backing = mGeometryFactory.createRectGeometry(Recti(128, 64, 128, 128), Color::BLACK);
			backing.mRenderQueue = 0xfe01;
			geometries.push_back(&backing);
			auto& image = mGeometryFactory.createTexturedRectGeometry(Recti(128, 64, 128, 128), mHdProofTexture, Color::WHITE, Color::TRANSPARENT);
			image.mRenderQueue = 0xfe02;
			geometries.push_back(&image);
		}
	}

	if (mHdInspectorMode >= 2)
		geometries.erase(std::remove_if(geometries.begin(), geometries.end(), [this](Geometry* g) { if (g->getType() == Geometry::Type::PLANE || g->getType() == Geometry::Type::SPRITE) return false; mGeometryFactory.destroy(*g); return true; }), geometries.end());
	std::stable_sort(geometries.begin(), geometries.end(),
					 [](const Geometry* a, const Geometry* b) { return a->mRenderQueue < b->mRenderQueue; });
}

const char* VideoOut::hdInspectorName(int mode)
{
	static const char* names[] = {"hd-normal", "original-full", "b-low", "b-high", "a-low", "a-high", "actors-low", "actors-high", "hd-background", "hd-terrain", "hd-priority"};
	return names[clamp(mode, 0, 10)];
}
void VideoOut::cycleHdInspector()
{
	mHdInspectorMode = (mHdInspectorMode + 1) % 11;
	mRequireGameScreenUpdate = true;
}
void VideoOut::captureHdLayers()
{
	const std::wstring folder = Configuration::instance().mAppDataPath + L"layer-inspection/" + std::to_wstring(SDL_GetTicks()) + L"/";
	FTX::FileSystem->createDirectory(folder);
	const uint8* ram = EmulatorInterface::instance().getRam();
	const std::vector<uint8> before(ram,ram+0x10000);
	bool saved = FTX::FileSystem->saveFile(folder + L"ram-before.bin",before);
	Json::Value state;
	state["schema_version"] = 1;
	state["simulation_frame"] = Application::instance().getSimulation().getFrameNumber();
	state["world_camera_x"] = mRenderParts->getSpacesManager().getWorldSpaceOffset().x;
	state["world_camera_y"] = mRenderParts->getSpacesManager().getWorldSpaceOffset().y;
	state["logical_width"] = mGameResolution.x;
	state["logical_height"] = mGameResolution.y;
	state["render_scale"] = mRenderScale;
	const auto& scroll = mRenderParts->getScrollOffsetsManager();
	state["vertical_column_scrolling"] = scroll.getVerticalScrolling();
	state["horizontal_scroll_mask"] = scroll.getHorizontalScrollMask();
	for (int set=0; set<4; ++set) {
		Json::Value offsets;
		offsets["no_repeat"] = scroll.getHorizontalScrollNoRepeat(set);
		for (int i=0; i<256; ++i) offsets["horizontal"].append(scroll.getScrollOffsetsH(set)[i]);
		for (int i=0; i<32; ++i) offsets["vertical"].append(scroll.getScrollOffsetsV(set)[i]);
		state["scroll_sets"].append(offsets);
	}
	for (const auto& plane : mRenderParts->getPlaneManager().getCustomPlanes()) {
		Json::Value custom;
		custom["source"] = plane.mSourcePlane;
		custom["scroll_set"] = plane.mScrollOffsets;
		custom["queue"] = plane.mRenderQueue;
		custom["x"] = plane.mRect.x; custom["y"] = plane.mRect.y;
		custom["width"] = plane.mRect.width; custom["height"] = plane.mRect.height;
		state["custom_planes"].append(custom);
	}
	const int savedMode = mHdInspectorMode;
	const bool savedInterpolation = mFrameInterpolation.mCurrentlyInterpolating;
	mFrameInterpolation.mCurrentlyInterpolating = false;
	for (int mode=0; mode<11; ++mode) {
		mHdInspectorMode = mode;
		renderGameScreen();
		Bitmap image; getScreenshot(image);
		const std::string name = hdInspectorName(mode);
		saved = image.save(folder + String(name).toStdWString() + L".png") && saved;
		Json::Value entry;
		entry["name"] = name;
		entry["geometries"] = (int)mGeometries.size();
		state["views"].append(entry);
	}
	const std::vector<uint8> after(ram,ram+0x10000);
	saved = FTX::FileSystem->saveFile(folder + L"ram-after.bin",after) && saved;
	state["gameplay_ram_unchanged"] = before == after;
	state["all_images_saved"] = saved;
	JsonHelper::saveFile(folder+L"state.json",state);
	mHdInspectorMode = savedMode;
	mFrameInterpolation.mCurrentlyInterpolating = savedInterpolation;
	renderGameScreen();
	RMX_LOG_INFO("HD layer inspection saved: " << WString(folder).toStdString() << "; RAM unchanged=" << (before == after));
}

void VideoOut::renderGameScreen()
{
	// Collect geometries to render
	clearGeometries();
	if (mRenderParts->getActiveDisplay())
	{
		collectGeometries(mGeometries);
	}

	// Render them
	mActiveRenderer->renderGameScreen(mGeometries);
}

void VideoOut::preRefreshDebugging()
{
	mRenderParts->getSpriteManager().clearLifetimeContext(RenderItem::LifetimeContext::OUTSIDE_FRAME);
}

void VideoOut::postRefreshDebugging()
{
	const bool hasNewRenderItems = !mRenderParts->getSpriteManager().getAddedItems().empty();
	mDebugDrawRenderingRequested = hasNewRenderItems || mPreviouslyHadNewRenderItems;
	mPreviouslyHadNewRenderItems = hasNewRenderItems;

	if (hasNewRenderItems)
	{
		mRenderParts->getSpriteManager().postRefreshDebugging();
	}
}

void VideoOut::renderDebugDraw(int debugDrawMode, const Recti& rect)
{
	mActiveRenderer->renderDebugDraw(debugDrawMode, rect);
}

void VideoOut::dumpDebugDraw(int debugDrawMode)
{
	if (debugDrawMode < 2)
	{
		mRenderParts->dumpPlaneContent(debugDrawMode);
	}
	else
	{
		mRenderParts->dumpPatternsContent();
	}
}
