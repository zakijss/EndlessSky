/* SpriteLoadManager.cpp
Copyright (c) 2026 by Amazinite

Endless Sky is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later version.

Endless Sky is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
this program. If not, see <https://www.gnu.org/licenses/>.
*/

#include "SpriteLoadManager.h"

#include "../Drawable.h"
#include "ImageSet.h"
#include "../Files.h"
#include "../Logger.h"
#include "../Preferences.h"
#include "Sprite.h"
#include "SpriteSet.h"
#include "../TaskQueue.h"

#ifdef ES_SOFT
#include "../soft/Raster.h"

#include <algorithm>
#include <cstdlib>
#include <vector>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#endif
#include <atomic>
#include <thread>
#include <map>
#include <queue>
#include <ranges>
#include <set>
#include <string_view>

using namespace std;

namespace {
	// If true, sprites will be loaded but not uploaded. Used when the game doesn't
	// need to create a game window (e.g. during testing or when in console-only mode)
	bool preventSpriteUpload = false;

	// Tracks the progress of loading the sprites when the game starts.
	std::atomic<bool> queuedAllImages = false;
	std::atomic<int> spritesLoaded = 0;
	std::atomic<int> totalSprites = 0;
	// List of image sets that are waiting to be loaded at game start.
	mutex imageQueueMutex;
	queue<shared_ptr<ImageSet>> imageQueue;

	// The root folders (starting from the images folder) that use deferred loading.
	set<string> deferredFolders;
	// The sprites that use deferred loading.
	map<const Sprite *, shared_ptr<ImageSet>> deferred;
	// Up to 20 landscape images will be preloaded at a time, with the oldest being culled to make room for new ones.
	constexpr int LANDSCAPE_LIMIT = 20;
	map<const Sprite *, int> preloadedLandscapes;
	// Stellar objects and thumbnails remain loaded for up to 100 in-game days before they're culled. This prevents
	// us from repeatedly reloading sprites that the player is frequently encountering.
	constexpr int DAY_LIMIT = 100;
	map<const Sprite *, int> loadedStellarObjects;
	map<const Sprite *, int> loadedThumbnails;
	// Scenes remain loaded for only one in-game day before they're culled, as they are not commonly requested.
	// Most scenes are only ever used in a single conversation, for example.
	set<const Sprite *> loadedScenes;
	// Missions and events can add new sprites to the player's current area that may need to be loaded.
	// The code that makes these changes may not have access to the TaskQueue in UI, so they
	// instead send a message to the SpriteLoadManager to tell the current Panel to recheck which
	// sprites should be loaded.
	bool recheckThumbnails = false;
	bool recheckStellarObjects = false;

	// Determine whether the given path or name is for a sprite whose loading
	// should be deferred until needed.
	bool IsDeferredFolder(const filesystem::path &path)
	{
		if(path.empty())
			return false;
#ifdef ES_SOFT
		// Software build (Miyoo): no image is decoded at startup; sprites load on demand.
		return true;
#else
		filesystem::path pathStart = *path.begin();
		return deferredFolders.contains(pathStart.string());
#endif
	}

	// Loads a sprite and queues it for upload to the GPU.
	void UnloadSprite(TaskQueue &queue, const Sprite *sprite)
	{
		// Don't unload sprites if they were never uploaded to begin with.
		if(preventSpriteUpload)
			return;
		// Unloading needs to be queued on the main thread.
		queue.Run({}, [name = sprite->Name()] { SpriteSet::Modify(name)->Unload(); });
	}

	// Functions for queueing the loading of sprites at game start.
	void LoadSpriteQueued(TaskQueue &queue, const shared_ptr<ImageSet> &image);
	// Loads a sprite from the image queue, recursively.
	void LoadSpriteQueued(TaskQueue &queue)
	{
		if(imageQueue.empty())
			return;

		// Start loading the next image in the list.
		// This is done to save memory on startup.
		LoadSpriteQueued(queue, imageQueue.front());
		imageQueue.pop();
	}

	// Loads a sprite from the given image, with progress tracking.
	// Recursively loads the next image in the queue, if any.
	void LoadSpriteQueued(TaskQueue &queue, const shared_ptr<ImageSet> &image)
	{
		// Deferred images are only minimally loaded so that their dimensions are known.
		Sprite *sprite = SpriteSet::Modify(image->Name());
		if(deferred.contains(sprite))
		{
			queue.Run([image, sprite] { image->LoadDimensions(sprite); },
				[&queue, image, sprite]
				{
#ifdef ES_SOFT
					image->UploadMasks(sprite);
#else
					(void)image;
					(void)sprite;
#endif
					++spritesLoaded;
					// Start loading the next image in the queue, if any.
					lock_guard lock(imageQueueMutex);
					LoadSpriteQueued(queue);
				});
		}
		else
		{
			queue.Run([image] { image->Load(); },
				[image, sprite, &queue]
				{
					image->Upload(sprite, !preventSpriteUpload);
					++spritesLoaded;

					// Start loading the next image in the queue, if any.
					lock_guard lock(imageQueueMutex);
					LoadSpriteQueued(queue);
				});
		}
	}
}



void SpriteLoadManager::Init(TaskQueue &queue, map<string, shared_ptr<ImageSet>> images)
{
	// From the name, strip out any frame number, plus the extension.
	for(auto &[name, imageSet] : images)
	{
		// This should never happen, but just in case:
		if(!imageSet)
			continue;

		// Reduce the set of images to those that are valid.
		imageSet->ValidateFrames();
		// Keep track of which images should use deferred loading.
		if(IsDeferredFolder(name))
			deferred[SpriteSet::Get(name)] = imageSet;
		lock_guard lock(imageQueueMutex);
		imageQueue.push(std::move(imageSet));
		++totalSprites;
	}
	queuedAllImages = true;

	// Launch the tasks to actually load the images, making sure not to exceed the amount
	// of tasks the main thread can handle in a single frame to limit peak memory usage.
	{
		lock_guard lock(imageQueueMutex);
		for(int i = 0; i < TaskQueue::MAX_SYNC_TASKS; ++i)
			LoadSpriteQueued(queue);
	}
}



void SpriteLoadManager::PreventSpriteUpload()
{
	preventSpriteUpload = true;
}



void SpriteLoadManager::FindDeferredFolders()
{
	// Landscape images are always deferred.
	if(Preferences::Has(Preferences::DEFER_LOADING_IMAGES))
		deferredFolders = {"land", "thumbnail", "outfit", "scene", "star", "planet"};
	else
		deferredFolders = {"land"};
}



double SpriteLoadManager::Progress()
{
	double spriteProgress = 0.;
	if(queuedAllImages)
	{
		if(!totalSprites)
			spriteProgress = 1.;
		else
			spriteProgress = static_cast<double>(spritesLoaded) / totalSprites;
	}
	return spriteProgress;
}



void SpriteLoadManager::LoadSprite(TaskQueue &queue, const shared_ptr<ImageSet> &image)
{
	queue.Run([image] { image->Load(); },
		[image] { image->Upload(SpriteSet::Modify(image->Name()), !preventSpriteUpload); });
}



bool SpriteLoadManager::IsDeferred(const Sprite *sprite)
{
	return deferred.contains(sprite);
}



void SpriteLoadManager::LoadDeferred(TaskQueue &queue, const Drawable &drawable)
{
	LoadDeferred(queue, drawable.GetSprite());
}



void SpriteLoadManager::LoadDeferred(TaskQueue &queue, const Sprite *sprite)
{
#ifdef ES_SOFT
	// The software renderer loads sprites through its own cache (one path, so an image is
	// never loaded twice at once). Single preloads become requests: the landscape before
	// landing, the stellar objects of a system, a conversation scene. Bulk ones (every
	// thumbnail on a sales map) are skipped: those load as they are drawn, within budget.
	(void)queue;
	if(sprite)
	{
		const string &name = sprite->Name();
		if(name.starts_with("land/") || name.starts_with("star/") || name.starts_with("planet/")
				|| name.starts_with("scene/"))
			RequestSprite(sprite);
	}
	return;
#endif
	// Make sure this sprite actually is one that uses deferred loading.
	auto dit = deferred.find(sprite);
	if(!sprite || dit == deferred.end())
		return;

	const string &name = sprite->Name();
	const shared_ptr<ImageSet> &image = dit->second;
	if(name.starts_with("land/"))
		LoadLandscape(queue, sprite, image);
	else if(name.starts_with("thumbnail/") || name.starts_with("outfit/"))
		LoadThumbnail(queue, sprite, image);
	else if(name.starts_with("star/") || name.starts_with("planet/"))
		LoadStellarObject(queue, sprite, image);
	else if(name.starts_with("scene/"))
		LoadScene(queue, sprite, image);
}



void SpriteLoadManager::CullOldImages(TaskQueue &queue)
{
	auto Cull = [&queue](map<const Sprite *, int> &loadedSprites) -> void {
		for(auto it = loadedSprites.begin(); it != loadedSprites.end(); )
		{
			++it->second;
			if(it->second >= DAY_LIMIT)
			{
				UnloadSprite(queue, it->first);
				it = loadedSprites.erase(it);
			}
			else
				++it;
		}
	};

	Cull(loadedStellarObjects);
	Cull(loadedThumbnails);

	for(const Sprite *sprite : loadedScenes)
		UnloadSprite(queue, sprite);
	loadedScenes.clear();
}



void SpriteLoadManager::SetRecheckThumbnails()
{
	recheckThumbnails = true;
}



bool SpriteLoadManager::RecheckThumbnails()
{

	bool ret = recheckThumbnails;
	recheckThumbnails = false;
	return ret;
}



void SpriteLoadManager::SetRecheckStellarObjects()
{
	recheckStellarObjects = true;
}



bool SpriteLoadManager::RecheckStellarObjects()
{
	bool ret = recheckStellarObjects;
	recheckStellarObjects = false;
	return ret;
}



void SpriteLoadManager::LoadLandscape(TaskQueue &queue, const Sprite *sprite, const shared_ptr<ImageSet> &image)
{
	// If this sprite is one of the currently loaded ones, there is no need to
	// load it again. But, make note of the fact that it is the most recently
	// asked-for sprite.
	map<const Sprite *, int>::iterator pit = preloadedLandscapes.find(sprite);
	if(pit != preloadedLandscapes.end())
	{
		for(auto &lastSeen : preloadedLandscapes | views::values)
			if(lastSeen < pit->second)
				++lastSeen;

		pit->second = 0;
		return;
	}

	// This sprite is not currently preloaded. Check to see whether we already
	// have the maximum number of sprites loaded, in which case the oldest one
	// must be unloaded to make room for this one.
	pit = preloadedLandscapes.begin();
	while(pit != preloadedLandscapes.end())
	{
		++pit->second;
		if(pit->second >= LANDSCAPE_LIMIT)
		{
			UnloadSprite(queue, pit->first);
			pit = preloadedLandscapes.erase(pit);
		}
		else
			++pit;
	}

	// Now, load all the files for this sprite.
	preloadedLandscapes[sprite] = 0;
	LoadSprite(queue, image);
}



void SpriteLoadManager::LoadStellarObject(TaskQueue &queue, const Sprite *sprite, const shared_ptr<ImageSet> &image)
{
	map<const Sprite *, int>::iterator it = loadedStellarObjects.find(sprite);
	if(it != loadedStellarObjects.end())
	{
		it->second = 0;
		return;
	}
	loadedStellarObjects[sprite] = 0;
	LoadSprite(queue, image);
}



void SpriteLoadManager::LoadThumbnail(TaskQueue &queue, const Sprite *sprite, const shared_ptr<ImageSet> &image)
{
	map<const Sprite *, int>::iterator it = loadedThumbnails.find(sprite);
	if(it != loadedThumbnails.end())
	{
		it->second = 0;
		return;
	}
	loadedThumbnails[sprite] = 0;
	LoadSprite(queue, image);
}



void SpriteLoadManager::LoadScene(TaskQueue &queue, const Sprite *sprite, const shared_ptr<ImageSet> &image)
{
	if(!loadedScenes.insert(sprite).second)
		return;

	LoadSprite(queue, image);
}



#ifdef ES_SOFT
namespace {
	// Never destroyed: at exit its workers may already be gone, and waiting would hang.
	TaskQueue &softQueue = *new TaskQueue;
	struct SoftEntry {
		int lastUsed = 0;
		bool pending = false;
	};
	map<const Sprite *, SoftEntry> softEntries;
	// Sprites asked for from any thread (preloads, IsLoaded checks), handled by PumpSprites.
	mutex requestMutex;
	vector<const Sprite *> requests;
	atomic<thread::id> mainThread{};
	int softFrame = 0;

	// Zoom levels of the art (folder suffix, drawn scale it is made for), smallest first.
	const char *const LEVEL_FOLDERS[] = {"images@0.4", "images@0.56", "images@0.8"};
	constexpr double LEVEL_SCALES[] = {.4, .56, .8};
	constexpr int LEVEL_COUNT = 3;
	// Sprite categories drawn at the camera's zoom (the level folders hold only these).
	// A plain array: loader threads still run while the program exits, after static objects
	// with destructors (a std::set here once) are gone.
	bool IsZoomed(const string &name)
	{
		static constexpr string_view ZOOMED[] = {"asteroid", "effect", "hardpoint", "planet", "projectile", "ship", "star"};
		const string_view category = string_view(name).substr(0, name.find('/'));
		return find(begin(ZOOMED), end(ZOOMED), category) != end(ZOOMED);
	}
	atomic<int> artLevel{-1};

	// Free memory (MemAvailable) in bytes, or 0 if unknown.
	uint64_t AvailableMemory()
	{
		uint64_t kb = 0;
		if(FILE *file = fopen("/proc/meminfo", "r"))
		{
			char line[128];
			while(fgets(line, sizeof(line), file))
				if(sscanf(line, "MemAvailable: %llu kB", reinterpret_cast<unsigned long long *>(&kb)) == 1)
					break;
			fclose(file);
		}
		return kb << 10;
	}

	// Texture memory allowed: at most 20 MB (ES_SPRITE_BUDGET_MB), and never more than the
	// textures already held plus what the system has free beyond a reserve. On the Miyoo the
	// rest of the game, Onion and any running apps share 103 MB; going past that pushes the game
	// into swap, and a jump to a new system (all new art) then drops to a frame a second.
	// Checked about once a second.
	constexpr uint64_t RESERVE = 16ull << 20, FLOOR = 6ull << 20;
	uint64_t SoftBudget()
	{
		static const uint64_t ceiling = []
		{
			const char *mb = getenv("ES_SPRITE_BUDGET_MB");
			return static_cast<uint64_t>(mb ? atoi(mb) : 20) << 20;
		}();
		static uint64_t budget = ceiling;
		static int lastCheck = -1000;
		if(softFrame - lastCheck >= 30)
		{
			lastCheck = softFrame;
			uint64_t available = AvailableMemory();
#ifdef __GLIBC__
			// Evicted textures can stay in the heap, where MemAvailable doesn't count them, and
			// the budget would shrink a little after every eviction: hand them back first.
			if(available && Raster::TextureBytes() + (available > RESERVE ? available - RESERVE : 0) < ceiling)
			{
				malloc_trim(0);
				available = AvailableMemory();
			}
#endif
			if(available)
			{
				const uint64_t held = Raster::TextureBytes();
				const uint64_t room = available > RESERVE ? available - RESERVE : 0;
				budget = clamp(held + room, FLOOR, ceiling);
			}
		}
		return budget;
	}

	// Frames a sprite stays safe from eviction after it was last drawn, less when memory is
	// tight (a jump: the old system's art is still "recent" when the new one arrives).
	int KeepFrames()
	{
		return SoftBudget() < (12ull << 20) ? 10 : 60;
	}
}



void SpriteLoadManager::UseSprite(const Sprite *sprite)
{
	// The list of deferred sprites is still being filled on a worker thread.
	if(!sprite || !queuedAllImages)
		return;
	SoftEntry &entry = softEntries[sprite];
	entry.lastUsed = softFrame;
	if(entry.pending || sprite->IsResident())
		return;
	auto it = deferred.find(sprite);
	if(it == deferred.end())
		return;
	entry.pending = true;
	shared_ptr<ImageSet> image = it->second;
	softQueue.Run([image] { image->Load(); },
		[image, sprite]
		{
			image->Upload(SpriteSet::Modify(sprite->Name()), true);
			softEntries[sprite].pending = false;
		});
}



int SpriteLoadManager::ArtLevel()
{
	return artLevel.load(memory_order_relaxed);
}



filesystem::path SpriteLoadManager::ArtPath(const filesystem::path &path, int level)
{
	if(level < 0 || level >= LEVEL_COUNT)
		return path;
	// .../images/<category>/... -> .../images@<scale>/<category>/...
	filesystem::path result;
	bool replaced = false;
	for(auto it = path.begin(); it != path.end(); ++it)
	{
		auto next = it;
		++next;
		if(!replaced && *it == "images" && next != path.end() && IsZoomed(next->string()))
		{
			result /= LEVEL_FOLDERS[level];
			replaced = true;
		}
		else
			result /= *it;
	}
	error_code error;
	return replaced && filesystem::exists(result, error) ? result : path;
}



void SpriteLoadManager::RequestSprite(const Sprite *sprite)
{
	if(!sprite)
		return;
	lock_guard<mutex> lock(requestMutex);
	requests.push_back(sprite);
}



bool SpriteLoadManager::OnMainThread()
{
	return this_thread::get_id() == mainThread.load();
}



void SpriteLoadManager::PumpSprites()
{
	mainThread = this_thread::get_id();
	vector<const Sprite *> requested;
	{
		lock_guard<mutex> lock(requestMutex);
		requested.swap(requests);
	}
	for(const Sprite *sprite : requested)
		UseSprite(sprite);
	softQueue.ProcessSyncTasks();
	++softFrame;
	// The art level for the view zoom: the smallest made for at least the drawn scale.
	static const bool haveLevels = filesystem::exists(Files::Resources() / LEVEL_FOLDERS[0]);
	if(haveLevels)
	{
		const double drawn = Preferences::ViewZoom() * Raster::Scale();
		int level = LEVEL_COUNT - 1;
		while(level > 0 && LEVEL_SCALES[level - 1] >= drawn - .01)
			--level;
		if(level != artLevel.load(memory_order_relaxed))
		{
			// shortcut: a load already under way finishes at the old level; it is replaced the
			// next time the zoom changes or the sprite is evicted.
			artLevel.store(level, memory_order_relaxed);
			Logger::Log(string("Art level for this zoom: ") + LEVEL_FOLDERS[level], Logger::Level::INFO);
			for(auto it = softEntries.begin(); it != softEntries.end(); )
				if(!it->second.pending && it->first->IsResident() && IsZoomed(it->first->Name()))
				{
					SpriteSet::Modify(it->first->Name())->Unload();
					it = softEntries.erase(it);
				}
				else
					++it;
		}
	}
	if(Raster::TextureBytes() <= SoftBudget())
		return;
	// Evict the least recently drawn sprites until under budget, never ones drawn lately.
	vector<pair<int, const Sprite *>> candidates;
	const int keepFrames = KeepFrames();
	for(const auto &[sprite, entry] : softEntries)
		if(!entry.pending && sprite->IsResident() && softFrame - entry.lastUsed > keepFrames)
			candidates.emplace_back(entry.lastUsed, sprite);
	sort(candidates.begin(), candidates.end());
	for(const auto &[lastUsed, sprite] : candidates)
	{
		SpriteSet::Modify(sprite->Name())->Unload();
		softEntries.erase(sprite);
		if(Raster::TextureBytes() <= SoftBudget())
			break;
	}
}
#endif
